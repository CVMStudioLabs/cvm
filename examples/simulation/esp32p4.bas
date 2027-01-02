REM ESP32-P4 simulator check. LED and button are virtual devices.
start = MILLIS()
IF GPIO_TOGGLE(LED_USER) THEN
    PRINT "LED on"
ELSE
    PRINT "LED off"
END IF
DELAY_MS 25
IF GPIO_GET(BUTTON_USER) THEN
    PRINT "pressed"
ELSE
    PRINT "released"
END IF
PRINT MILLIS() - start
