REM Move a repeating series of sample levels across the display.
FUNCTION main()
    status = GFX_BEGIN(CVM_OLED_ADDRESS)
    IF status <> 0 THEN
        PRINT GFX_ERROR(status)
        RETURN status
    END IF
    FOR frame = 0 TO 6
        errors = GFX_CLEAR()
        errors = errors + GFX_TEXT(4, 2, "LEVELS", 1, GFX_ON)
        errors = errors + GFX_LINE(2, 61, 125, 61, GFX_ON)
        FOR bar = 0 TO 9
            height = 6 + ((bar + frame) * 13 MOD 40)
            errors = errors + GFX_FILL_RECT(8 + bar * 12, 61 - height, 3, height, GFX_ON)
        NEXT bar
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
