#include "hal.h"

void cvm_console_attach(Cvm *vm, const CvmConsole *console) {
  vm->context = console ? console->context : NULL;
  vm->input = console ? console->input : NULL;
  vm->output = console ? console->output : NULL;
}
