REM Draw the same frame as graphics.c. Use 60 for a panel at 0x3C.
IF GFX_BEGIN(61) = CVM_I2C_OK THEN
    GFX_RECT(0, 0, 128, 64, GFX_ON)
    GFX_TEXT(5, 6, "CVM STUDIO", 2, GFX_ON)
    GFX_LINE(5, 24, 122, 24, GFX_ON)
    GFX_CIRCLE(17, 43, 12, GFX_ON)
    GFX_FILL_CIRCLE(17, 43, 3, GFX_ON)
    GFX_LINE(30, 44, 40, 44, GFX_ON)
    GFX_LINE(40, 44, 46, 32, GFX_ON)
    GFX_LINE(46, 32, 52, 54, GFX_ON)
    GFX_LINE(52, 54, 58, 44, GFX_ON)
    GFX_LINE(58, 44, 66, 44, GFX_ON)
    GFX_FILL_RECT(72, 32, 49, 13, GFX_ON)
    GFX_FONT(GFX_SMALL)
    GFX_TEXT(74, 36, "PICO 2", 1, GFX_OFF)
    GFX_BITMAP(110, 34, 8, 8, "0066FFFF7E3C1800", GFX_OFF)
    GFX_TEXT(73, 50, "HELLO WORLD!", 1, GFX_ON)
    IF GFX_SHOW() <> CVM_I2C_OK THEN
        PRINT "Display write failed"
    END IF
ELSE
    PRINT "Check the OLED address and connection"
END IF
