/** @file Bind board operations to the shared, versioned HAL ABI. */
typedef struct {
  const char *name;
  int id, count;
} DeviceCall;
static const DeviceCall devices[] = {{"gpio_toggle", CVM_GPIO_TOGGLE, 1},
                                     {"gpio_get", CVM_GPIO_GET, 1},
                                     {"gpio_set", CVM_GPIO_SET, 1},
                                     {"gpio_clear", CVM_GPIO_CLEAR, 1},
                                     {"gpio_read", CVM_GPIO_READ, 0},
                                     {"millis", CVM_MILLIS, 0},
                                     {"delay_ms", CVM_DELAY_MS, 1},
                                     {"hal_version", CVM_HAL_VERSION, 0},
                                     {"hal_available", CVM_HAL_AVAILABLE, 2},
                                     {NULL, 0, 0}};
/** Look up supported services without assuming board availability. */
static const DeviceCall *device_call(const char *name) {
  const DeviceCall *p;
  for (p = devices; p->name; p++)
    if (!strcmp(p->name, name))
      return p;
  return NULL;
}
static int invoke_device(const DeviceCall *p, int *args, int n) {
  int i;
  if (!compact)
    fail("hardware requires CVM2");
  if (n != p->count)
    fail("wrong device argument count");
  for (i = 0; i < n; i++) {
    if (types[args[i]] != INTEGER)
      fail("expected integer device argument");
    emit(PUSH, args[i], 0, 0, NULL, 0);
  }
  return result(NATIVE, p->id, n);
}
/** Commands such as DELAY_MS 250 are also valid as expressions. */
static void device_statement(const DeviceCall *p) {
  int args[4], n = 0;
  int parens = take('(');
  if (p->count) {
    do {
      if (n == 4)
        fail("too many arguments");
      args[n++] = expression(0, 0);
    } while (take(','));
  }
  if (parens)
    need(')');
  invoke_device(p, args, n);
}
