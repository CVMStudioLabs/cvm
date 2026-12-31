REM Sweep a needle along a semicircle using integer offsets.
FUNCTION main()
    DIM dx(7) AS INTEGER
    DIM dy(7) AS INTEGER
    dx(0) = -54
    dy(0) = 0
    dx(1) = -47
    dy(1) = 27
    dx(2) = -27
    dy(2) = 47
    dx(3) = 0
    dy(3) = 54
    dx(4) = 27
    dy(4) = 47
    dx(5) = 47
    dy(5) = 27
    dx(6) = 54
    dy(6) = 0
    status = GFX_BEGIN(CVM_OLED_ADDRESS)
    IF status <> 0 THEN
        PRINT GFX_ERROR(status)
        RETURN status
    END IF
    FOR frame = 0 TO 6
        errors = GFX_CLEAR()
        FOR tick = 0 TO 6
            errors = errors + GFX_FILL_CIRCLE(64 + dx(tick), 58 - dy(tick), 2, GFX_ON)
        NEXT tick
        errors = errors + GFX_LINE(64, 58, 64 + dx(frame), 58 - dy(frame), GFX_ON)
        errors = errors + GFX_FILL_CIRCLE(64, 58, 3, GFX_ON)
        errors = errors + GFX_TEXT(2, 47, "0", 1, GFX_ON)
        errors = errors + GFX_TEXT(110, 47, "60", 1, GFX_ON)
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
