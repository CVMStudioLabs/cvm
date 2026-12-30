/** @file Shared shell and MON1 operations. */
#include "session.h"
#define IS(s) (!strcmp(v[0], s))
/* Some libc headers implement strcpy and sprintf as fortified macros. */
#ifdef CVM_PICO2
#define EXTRA_COMMANDS "STAGE "
#ifdef __riscv
#define MONITOR_CPU "Hazard3"
#else
#define MONITOR_CPU "Cortex-M33"
#endif
#define INFO_FORMAT "CVM %s pico2 " MONITOR_CPU " CVM1 CVM2 MON1 DBG1 CELL1 GWORD1 GVALUE1 max_image=%lu"
#else
#define EXTRA_COMMANDS "LOAD XMODEM QUIT "
#define INFO_FORMAT "CVM %s hosted CVM1 CVM2 MON1 sim-pico2 CELL1 GWORD1 GVALUE1 max_image=%lu"
#endif

/** Format only fixed messages, checked names and machine words. */
const char *request(int n, char **v) {
  strcpy(response, "OK");
  if (n == 1 && IS("HELP"))
    strcpy(response, "HELP INFO MEM DEVICES CHECKSUM "
                     EXTRA_COMMANDS
                     "VERIFY BEGIN WRITE "
                     "COMMIT CANCEL DIR DELETE AUTORUN RUN STATUS STOP PAUSE "
                     "CONTINUE RESET RESTART REBOOT INPUT READ CONSOLE DEBUG "
                     "BREAK STEP REGS CELL LOCAL GWORD GVALUE");
  else if (n == 1 && IS("INFO"))
    sprintf(response, INFO_FORMAT, CVM_VERSION, (unsigned long)LIMIT);
  else if (n == 1 && IS("MEM"))
    sprintf(response, "ram=%u registers=%u frames=%u", RAM, REGISTERS, FRAMES);
  else if (n == 2 && IS("CHECKSUM")) {
    int i = slot_number(&store, v[1]);
    if (i < 0 || !store.slots[i].length)
      return "unknown application";
    sprintf(response, "%lu", (unsigned long)fingerprint(&store.slots[i]));
  } else if (n == 1 && IS("DIR")) {
    int i;
    response[0] = 0;
    for (i = 0; i < SLOTS; i++) {
      Slot *slot = &store.slots[i];
      if (slot->length)
        sprintf(response + strlen(response), "%s %lu%s\n", slot->name,
                (unsigned long)slot->length,
                store.boot == (unsigned)i + 1 ? " autorun" : "");
    }
    strcat(response, "END");
  } else if (IS("DELETE") || IS("AUTORUN")) {
    if (active() || n != 2 || !slot_change(&store, v[1], IS("DELETE")))
      return "cannot update directory";
  } else if (IS("LOAD") || IS("XMODEM") || IS("VERIFY") || IS("BEGIN") ||
             IS("STAGE") || IS("WRITE") || IS("COMMIT") || IS("CANCEL")) {
    if (active())
      return "stop guest first";
    if (cell_session() && !IS("BEGIN") && !IS("WRITE") && !IS("CANCEL"))
      return "RESET interactive session first";
    return transfer(n, v);
  } else
    return control(n, v);
  return NULL;
}
