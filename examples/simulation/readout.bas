REM Example values only. No temperature or humidity sensor is sampled.
temperature = 23
humidity = 52
IF GFX_BEGIN(61) = CVM_I2C_OK THEN
    GFX_TEXT(3, 2, "SAMPLE DATA", 1, GFX_ON)
    GFX_LINE(3, 12, 124, 12, GFX_ON)
    GFX_TEXT(3, 19, STR$(temperature) + " C", 2, GFX_ON)
    GFX_TEXT(3, 41, STR$(humidity) + " % RH", 2, GFX_ON)
    IF GFX_SHOW() <> CVM_I2C_OK THEN
        PRINT "Display write failed"
    END IF
ELSE
    PRINT "Check the OLED address and connection"
END IF
