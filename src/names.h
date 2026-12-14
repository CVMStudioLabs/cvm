#ifndef CVM_NAMES_H
#define CVM_NAMES_H
static const char *opcode_names[] = {
    "ENTER", "IMM",  "MOV",   "LOCAL", "LOAD",  "STORE", "COPY", "FILL", "ADD",
    "SUB",   "MUL",  "UDIV",  "SDIV",  "UREM",  "SREM",  "AND",  "OR",   "XOR",
    "SHL",   "SHR",  "SAR",   "EQ",    "NE",    "ULT",   "ULE",  "SLT",  "SLE",
    "JMP",   "JNZ",  "PUSH",  "CALL",  "RET",   "OUT",   "IN",   "PUTS", "ADDI",
    "SUBI",  "MULI", "UDIVI", "SDIVI", "UREMI", "SREMI", "ANDI", "ORI",  "XORI",
    "SHLI",  "SHRI", "SARI",  "EQI",   "NEI",   "ULTI",  "ULEI", "SLTI", "SLEI",
    "JZ",    "BGEI", "BGEUI", "CALLD", "CALL1", "NATIVE"};
#endif
