REM Initialize a blank display.
FUNCTION main()
    status = GFX_BEGIN(CVM_OLED_ADDRESS)
    IF status <> CVM_I2C_OK THEN
        PRINT "OLED initialization failed. Check the I2C address, SDA, SCL and power."
        RETURN status
    END IF
    errors = 0
    REM Add drawing calls here. For example, uncomment the next line.
    REM errors = errors + GFX_PIXEL(64, 32, GFX_ON)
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
