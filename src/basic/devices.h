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
                                     {"i2c_read", CVM_I2C_READ, 2},
                                     {"i2c_write", CVM_I2C_WRITE, 3},
                                     {"spi_transfer", CVM_SPI_TRANSFER, 1},
                                     {"uart_write", CVM_UART_WRITE, 1},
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
/** Use the C drivers directly. Keep status separate from a signed sample. */
static int peripheral(const char *name, int *a, int n) {
  int temp, status, data[4];
  int celsius = !strcmp(name, "tmp102_celsius");
  if (!strcmp(name, "tmp102_read") || !strcmp(name, "tmp102_available") ||
      celsius) {
    if (n)
      fail("TMP102 functions take no arguments");
    temp = result(LOCAL, reserve(4), 0);
    emit(STORE, result(IMM, 0, 0), temp, 4, NULL, 0);
    status = call("tmp102_sample", 0, &temp, 1);
    if (!strcmp(name, "tmp102_available"))
      return result(EQ, status, result(IMM, CVM_I2C_OK, 0));
    data[0] = result(LOAD, temp, 4);
    data[1] =
        result(ADD, result(MUL, result(EQ, status, result(IMM, 0, 0)), data[0]),
               result(MUL, result(NE, status, result(IMM, 0, 0)),
                      result(IMM, celsius ? 32768 * 16 : 32768, 0)));
    if (celsius)
      return numeric(SDIV, convert(data[1], REAL), result(IMM, 16, 0));
    return data[1];
  }
  if (!strcmp(name, "oled_init")) {
    if (n != 1 || types[a[0]])
      fail("expected OLED address");
    return call("oled_begin", 0, a, 1);
  }
  if (!strcmp(name, "oled_page")) {
    if (n != 3 || types[a[0]] || types[a[1]] || types[a[2]] != STRING)
      fail("expected page, column and pixel bytes");
    data[0] = a[0];
    data[1] = a[1];
    data[2] = a[2];
    data[3] = call("strlen", 0, a + 2, 1);
    return call("oled_page", 0, data, 4);
  }
  return -1;
}
