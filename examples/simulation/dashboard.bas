REM Show synthetic climate readings. No sensor is sampled.
FUNCTION main()
    status = GFX_BEGIN(CVM_OLED_ADDRESS)
    IF status <> 0 THEN
        PRINT GFX_ERROR(status)
        RETURN status
    END IF
    FOR frame = 0 TO 6
        errors = GFX_CLEAR()
        temperature = 20 + frame
        humidity = 60 - frame * 2
        errors = errors + GFX_TEXT(4, 2, "SIMULATED DATA", 1, GFX_ON)
        errors = errors + GFX_LINE(3, 12, 124, 12, GFX_ON)
        errors = errors + GFX_TEXT(4, 18, STR$(temperature) + " C", 2, GFX_ON)
        errors = errors + GFX_TEXT(4, 41, STR$(humidity) + " % RH", 2, GFX_ON)
        IF errors <> 0 THEN
            PRINT GFX_ERROR(CVM_I2C_RANGE)
            RETURN CVM_I2C_RANGE
        END IF
        status = GFX_SHOW()
        IF status <> 0 THEN
            PRINT GFX_ERROR(status)
            RETURN status
        END IF
        DELAY_MS 250
    NEXT frame
    RETURN 0
END FUNCTION
