#ifndef CVM_ISA_H
#define CVM_ISA_H
#define COMPACT_MAGIC "CVM2"
#define WIDE 128u
#define MAGIC "CVM1"
#ifndef MEMORY
#define MEMORY (4u * 1024 * 1024)
#endif
#define MAX_CODE (1024u * 1024)
#ifndef MAX_REGS
#define MAX_REGS 65536u
#endif
enum Opcode {
  ENTER,
  IMM,
  MOV,
  LOCAL,
  LOAD,
  STORE,
  COPY,
  FILL,
  ADD,
  SUB,
  MUL,
  UDIV,
  SDIV,
  UREM,
  SREM,
  AND,
  OR,
  XOR,
  SHL,
  SHR,
  SAR,
  EQ,
  NE,
  ULT,
  ULE,
  SLT,
  SLE,
  JMP,
  JNZ,
  PUSH,
  CALL,
  RET,
  OUT,
  IN,
  PUTS,
  ADDI,
  SUBI,
  MULI,
  UDIVI,
  SDIVI,
  UREMI,
  SREMI,
  ANDI,
  ORI,
  XORI,
  SHLI,
  SHRI,
  SARI,
  EQI,
  NEI,
  ULTI,
  ULEI,
  SLTI,
  SLEI,
  JZ,
  BGEI,
  BGEUI,
  CALLD,
  CALL1,
  NATIVE,
  LAST_OPCODE = NATIVE
};
#endif
