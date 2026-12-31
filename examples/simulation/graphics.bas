REM Draw the same frame as graphics.c. Select the address in Project settings.
FUNCTION main()
    status = GFX_BEGIN(CVM_OLED_ADDRESS)
    IF status <> CVM_I2C_OK THEN
        PRINT "OLED initialization failed. Check the I2C address, SDA, SCL and power."
        RETURN status
    END IF
    errors = 0
    errors = errors + GFX_RECT(0, 0, 128, 64, GFX_ON)
    errors = errors + GFX_TEXT(5, 6, "CVM STUDIO", 2, GFX_ON)
    errors = errors + GFX_LINE(5, 24, 122, 24, GFX_ON)
    errors = errors + GFX_CIRCLE(17, 43, 12, GFX_ON)
    errors = errors + GFX_FILL_CIRCLE(17, 43, 3, GFX_ON)
    errors = errors + GFX_LINE(30, 44, 40, 44, GFX_ON)
    errors = errors + GFX_LINE(40, 44, 46, 32, GFX_ON)
    errors = errors + GFX_LINE(46, 32, 52, 54, GFX_ON)
    errors = errors + GFX_LINE(52, 54, 58, 44, GFX_ON)
    errors = errors + GFX_LINE(58, 44, 66, 44, GFX_ON)
    errors = errors + GFX_FILL_RECT(72, 32, 49, 13, GFX_ON)
    errors = errors + GFX_FONT(GFX_SMALL)
    errors = errors + GFX_TEXT(74, 36, "PICO 2", 1, GFX_OFF)
    errors = errors + GFX_BITMAP(110, 34, 8, 8, "0066FFFF7E3C1800", GFX_OFF)
    errors = errors + GFX_TEXT(73, 50, "HELLO WORLD!", 1, GFX_ON)
    IF errors <> 0 THEN
        PRINT "Invalid OLED drawing. Check dimensions, colors, scale (1-8) and bitmap data."
        RETURN CVM_I2C_RANGE
    END IF
    status = GFX_SHOW()
    IF status <> CVM_I2C_OK THEN
        PRINT "OLED write failed. Check the display connection."
    END IF
    RETURN status
END FUNCTION
