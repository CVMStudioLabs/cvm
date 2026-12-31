REM Example values only. No temperature or humidity sensor is sampled.
FUNCTION main()
    temperature = 23
    humidity = 52
    status = GFX_BEGIN(CVM_OLED_ADDRESS)
    IF status <> CVM_I2C_OK THEN
        PRINT "OLED initialization failed. Check the I2C address, SDA, SCL and power."
        RETURN status
    END IF
    errors = 0
    errors = errors + GFX_TEXT(3, 2, "SAMPLE DATA", 1, GFX_ON)
    errors = errors + GFX_LINE(3, 12, 124, 12, GFX_ON)
    errors = errors + GFX_TEXT(3, 19, STR$(temperature) + " C", 2, GFX_ON)
    errors = errors + GFX_TEXT(3, 41, STR$(humidity) + " % RH", 2, GFX_ON)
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
