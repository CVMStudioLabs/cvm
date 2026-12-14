file(READ embedded.cvm bytes HEX)
string(REGEX REPLACE "(..)" "0x\\1,\n" entries "${bytes}")
file(WRITE counter.inc "${entries}")
