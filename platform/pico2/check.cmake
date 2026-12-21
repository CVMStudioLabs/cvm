# The binary starts at offset zero. Keep the last 392 KiB for the store.
file(SIZE "${IMAGE}" bytes)
math(EXPR limit "4 * 1024 * 1024 - 392 * 1024")
if(bytes GREATER limit)
  message(FATAL_ERROR "Monitor overlaps application flash")
endif()
