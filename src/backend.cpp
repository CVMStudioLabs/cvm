#include "tool_version.h"
#include "isa.h"
#include <fstream>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Support/SourceMgr.h>
#include <map>
using namespace llvm;
using W = uint32_t;
struct Ins {
  W op, a, b, c;
};
[[noreturn]] static void fail(StringRef why, const Value *v = nullptr) {
  errs() << "cvmcc: " << why;
  if (v)
    errs() << "  " << *v;
  errs() << "\n";
  exit(1);
}
static W bits(Type *t) {
  if (t->isPointerTy())
    return 32;
  if (t->isIntegerTy() && t->getIntegerBitWidth() <= 32)
    return t->getIntegerBitWidth();
  fail("expected an integer or pointer of at most 32 bits");
}
struct Backend {
  const DataLayout &dl;
  std::vector<Ins> code;
  std::vector<unsigned char> data;
  std::map<Value *, W> addresses, regs;
  std::vector<std::pair<W, Value *>> fixups;
  W next, frame;
  Backend(Module &m) : dl(m.getDataLayout()), data(16) {}
  W emit(W op, W a = 0, W b = 0, W c = 0) {
    if (code.size() >= MAX_CODE)
      fail("program too large");
    code.push_back({op, a, b, c});
    return code.size() - 1;
  }
  W allocate(W &used, uint64_t size, uint64_t align) {
    uint64_t start = alignTo((uint64_t)used, align);
    if (start > MEMORY || size > MEMORY - start)
      fail("object too large");
    used = start + size;
    return start;
  }
  W constant(Constant *v) {
    if (v->isNullValue() || isa<UndefValue>(v))
      return 0;
    if (auto *i = dyn_cast<ConstantInt>(v)) {
      bits(i->getType());
      return i->getZExtValue();
    }
    if (addresses.count(v))
      return addresses.at(v);
    if (auto *g = dyn_cast<GEPOperator>(v)) {
      APInt offset(32, 0);
      if (g->accumulateConstantOffset(dl, offset))
        return constant(cast<Constant>(g->getPointerOperand())) +
               offset.getZExtValue();
    }
    if (auto *e = dyn_cast<ConstantExpr>(v);
        e && e->isCast() && bits(e->getType()) == 32)
      return constant(e->getOperand(0));
    fail("unsupported constant or unresolved symbol", v);
  }
  void init(Constant *v, W p) {
    if (v->isNullValue() || isa<UndefValue>(v))
      return;
    Type *t = v->getType();
    if (auto *s = dyn_cast<StructType>(t)) {
      for (W i = 0; i < s->getNumElements(); i++)
        init(v->getAggregateElement(i),
             p + dl.getStructLayout(s)->getElementOffset(i));
    } else if (auto *a = dyn_cast<ArrayType>(t)) {
      for (W i = 0; i < a->getNumElements(); i++)
        init(v->getAggregateElement(i),
             p + i * dl.getTypeAllocSize(a->getElementType()));
    } else {
      W x = constant(v);
      for (W i = 0; i < dl.getTypeStoreSize(t); i++)
        data.at(p + i) = x >> (8 * i);
    }
  }
  W imm(W n) {
    W r = next++;
    emit(IMM, r, n);
    return r;
  }
  W reg(Value *v) {
    if (regs.count(v))
      return regs.at(v);
    if (isa<Function>(v)) {
      W r = next++;
      fixups.emplace_back(emit(IMM, r), v);
      return r;
    }
    return imm(constant(cast<Constant>(v)));
  }
  W binary(W op, W x, W y) {
    W r = next++;
    emit(op, r, x, y);
    return r;
  }
  W extend(W r, W n) {
    if (n == 32)
      return r;
    W shift = imm(32 - n);
    return binary(SAR, binary(SHL, r, shift), shift);
  }
  void mask(W r, W n) {
    if (n < 32)
      emit(AND, r, r, imm((W(1) << n) - 1));
  }
  // Copy phi inputs simultaneously on each incoming control-flow edge.
  void edge(BasicBlock *from, BasicBlock *to) {
    std::vector<std::pair<W, W>> copies;
    for (auto &phi : to->phis()) {
      W tmp = next++;
      emit(MOV, tmp, reg(phi.getIncomingValueForBlock(from)));
      copies.emplace_back(reg(&phi), tmp);
    }
    for (auto [dst, src] : copies)
      emit(MOV, dst, src);
    fixups.emplace_back(emit(JMP), to);
  }
  void instruction(Instruction &i) {
    W d = regs.at(&i);
    auto arg = [&](W n) { return reg(i.getOperand(n)); };
    if (isa<PHINode>(i))
      return;
    if (auto *a = dyn_cast<AllocaInst>(&i)) {
      if (!a->isStaticAlloca())
        fail("dynamic allocation", a);
      W offset = allocate(frame, a->getAllocationSize(dl).value(),
                          a->getAlign().value());
      emit(LOCAL, d, offset);
      return;
    }
    if (auto *g = dyn_cast<GEPOperator>(&i)) {
      SmallMapVector<Value *, APInt, 4> vars;
      APInt offset(32, 0);
      if (!g->collectOffset(dl, 32, vars, offset))
        fail("unsupported address", g);
      emit(ADD, d, arg(0), imm(offset.getZExtValue()));
      for (auto &kv : vars)
        emit(ADD, d, d,
             binary(MUL, reg(kv.first), imm(kv.second.getZExtValue())));
      return;
    }
    if (isa<LoadInst>(i)) {
      emit(LOAD, d, arg(0), dl.getTypeStoreSize(i.getType()));
      mask(d, bits(i.getType()));
      return;
    }
    if (isa<StoreInst>(i)) {
      Type *t = i.getOperand(0)->getType();
      bits(t);
      emit(STORE, arg(0), arg(1), dl.getTypeStoreSize(t));
      return;
    }
    if (auto *b = dyn_cast<BranchInst>(&i)) {
      if (b->isConditional()) {
        W j = emit(JNZ, reg(b->getCondition()));
        edge(i.getParent(), b->getSuccessor(1));
        code[j].b = code.size();
      }
      edge(i.getParent(), b->getSuccessor(0));
      return;
    }
    if (auto *s = dyn_cast<SwitchInst>(&i)) {
      W r = reg(s->getCondition());
      for (auto k : s->cases()) {
        W j = emit(JNZ, binary(NE, r, reg(k.getCaseValue())));
        edge(i.getParent(), k.getCaseSuccessor());
        code[j].b = code.size();
      }
      edge(i.getParent(), s->getDefaultDest());
      return;
    }
    if (isa<ReturnInst>(i)) {
      emit(RET, i.getNumOperands() ? arg(0) : imm(0));
      return;
    }
    if (auto *call = dyn_cast<CallInst>(&i)) {
      if (isa<MemTransferInst>(i)) {
        emit(COPY, arg(0), arg(1), arg(2));
        return;
      }
      if (isa<MemSetInst>(i)) {
        emit(FILL, arg(0), arg(1), arg(2));
        return;
      }
      auto *f = call->getCalledFunction();
      if (f && f->isDeclaration()) {
        auto name = f->getName();
        if (name == "putchar" && call->arg_size() == 1)
          emit(OUT, d, arg(0));
        else if (name == "puts" && call->arg_size() == 1)
          emit(PUTS, d, arg(0));
        else if (name == "getchar" && !call->arg_size())
          emit(IN, d);
        else
          fail("unsupported external call", call);
        return;
      }
      for (auto &a : call->args())
        emit(PUSH, reg(a.get()));
      emit(CALL, d, reg(call->getCalledOperand()));
      return;
    }
    if (isa<CastInst>(i)) {
      W n = bits(i.getOperand(0)->getType()), x = arg(0);
      emit(MOV, d, isa<SExtInst>(i) ? extend(x, n) : x);
      mask(d, bits(i.getType()));
      return;
    }
    if (isa<SelectInst>(i)) {
      emit(MOV, d, arg(1));
      W j = emit(JNZ, arg(0));
      emit(MOV, d, arg(2));
      code[j].b = code.size();
      return;
    }
    if (auto *cmp = dyn_cast<ICmpInst>(&i)) {
      W x = arg(0), y = arg(1), n = bits(i.getOperand(0)->getType());
      if (cmp->isSigned()) {
        x = extend(x, n);
        y = extend(y, n);
      }
      auto pred = cmp->getPredicate();
      if (pred == CmpInst::ICMP_UGT || pred == CmpInst::ICMP_UGE ||
          pred == CmpInst::ICMP_SGT || pred == CmpInst::ICMP_SGE) {
        std::swap(x, y);
        pred = cmp->getSwappedPredicate();
      }
      switch (pred) {
      case CmpInst::ICMP_EQ:
        emit(EQ, d, x, y);
        break;
      case CmpInst::ICMP_NE:
        emit(NE, d, x, y);
        break;
      case CmpInst::ICMP_ULT:
        emit(ULT, d, x, y);
        break;
      case CmpInst::ICMP_ULE:
        emit(ULE, d, x, y);
        break;
      case CmpInst::ICMP_SLT:
        emit(SLT, d, x, y);
        break;
      case CmpInst::ICMP_SLE:
        emit(SLE, d, x, y);
        break;
      default:
        fail("bad comparison", &i);
      }
      return;
    }
    if (isa<BinaryOperator>(i)) {
      static const std::map<unsigned, W> ops = {
          {Instruction::Add, ADD},   {Instruction::Sub, SUB},
          {Instruction::Mul, MUL},   {Instruction::UDiv, UDIV},
          {Instruction::SDiv, SDIV}, {Instruction::URem, UREM},
          {Instruction::SRem, SREM}, {Instruction::And, AND},
          {Instruction::Or, OR},     {Instruction::Xor, XOR},
          {Instruction::Shl, SHL},   {Instruction::LShr, SHR},
          {Instruction::AShr, SAR}};
      if (!ops.count(i.getOpcode()))
        fail("unsupported arithmetic", &i);
      W op = ops.at(i.getOpcode()), x = arg(0), y = arg(1),
        n = bits(i.getType());
      if (op == SDIV || op == SREM || op == SAR)
        x = extend(x, n);
      if (op == SDIV || op == SREM)
        y = extend(y, n);
      emit(op, d, x, y);
      mask(d, n);
      return;
    }
    fail("unsupported instruction", &i);
  }
  void function(Function &f) {
    if (f.isVarArg())
      fail("variadic functions unsupported", &f);
    next = 0;
    frame = 0;
    regs.clear();
    W start = emit(ENTER);
    addresses[&f] = start;
    for (auto &a : f.args()) {
      bits(a.getType());
      regs[&a] = next++;
    }
    for (auto &block : f)
      for (auto &i : block) {
        if (!i.getType()->isVoidTy())
          bits(i.getType());
        regs[&i] = next++;
      }
    for (auto &a : f.args())
      if (a.hasByValAttr()) {
        W size = dl.getTypeAllocSize(a.getParamByValType());
        W offset = allocate(frame, size, 16), r = next++;
        emit(LOCAL, r, offset);
        emit(COPY, r, reg(&a), imm(size));
        regs[&a] = r;
      }
    for (auto &block : f) {
      addresses[&block] = code.size();
      for (auto &i : block)
        instruction(i);
    }
    if (next > MAX_REGS)
      fail("function requires too many registers");
    frame = alignTo(frame, 16);
    code[start] = {ENTER, next, (W)f.arg_size(), frame};
    for (W j = start; j < code.size(); j++)
      if (code[j].op == LOCAL)
        code[j].b = frame - code[j].b;
  }
  void compile(Module &m, const char *path) {
    auto *main = m.getFunction("main");
    if (!main || main->isDeclaration() || main->arg_size() ||
        !main->getReturnType()->isIntegerTy(32))
      fail("expected int main(void)");
    W used = 16;
    for (auto &g : m.globals()) {
      if (!g.hasInitializer())
        fail("undefined global", &g);
      addresses[&g] = allocate(used, dl.getTypeAllocSize(g.getValueType()),
                               g.getAlign().valueOrOne().value());
    }
    data.resize(alignTo(used, 16));
    // Index zero denotes a null function pointer.
    emit(JMP, 0);
    for (auto &f : m)
      if (!f.isDeclaration())
        function(f);
    for (auto [j, v] : fixups) {
      if (!addresses.count(v))
        fail("unresolved symbol", v);
      if (code[j].op == JMP)
        code[j].a = addresses.at(v);
      else
        code[j].b = addresses.at(v);
    }
    for (auto &g : m.globals())
      init(g.getInitializer(), addresses.at(&g));
    std::ofstream out(path, std::ios::binary);
    auto word = [&](W x) {
      for (int i = 0; i < 4; i++)
        out.put((x >> (8 * i)) & 255);
    };
    out.write(MAGIC, 4);
    word(addresses.at(main));
    word(data.size());
    word(code.size());
    out.write((char *)data.data(), data.size());
    for (auto i : code) {
      word(i.op);
      word(i.a);
      word(i.b);
      word(i.c);
    }
    out.close();
    if (!out)
      fail("cannot write output");
  }
};
int main(int argc, char **argv) {
  if (version_requested(argc, argv))
    return 0;
  if (argc != 3)
    return 2;
  LLVMContext ctx;
  SMDiagnostic err;
  auto m = parseIRFile(argv[1], err, ctx);
  if (!m) {
    err.print("cvmcc", errs());
    return 1;
  }
  Backend(*m).compile(*m, argv[2]);
}
