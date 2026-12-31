REM Initialize a blank display.
FUNCTION main()
    status = GFX_BEGIN(CVM_OLED_ADDRESS)
    IF status <> CVM_I2C_OK THEN
        PRINT GFX_ERROR(status)
        RETURN status
    END IF
    errors = 0
    REM Add drawing calls here. For example, uncomment the next line.
    REM errors = errors + GFX_PIXEL(64, 32, GFX_ON)
    IF errors <> 0 THEN
        PRINT GFX_ERROR(CVM_I2C_RANGE)
        RETURN CVM_I2C_RANGE
    END IF
    status = GFX_SHOW()
    IF status <> CVM_I2C_OK THEN
        PRINT GFX_ERROR(status)
    END IF
    RETURN status
END FUNCTION
