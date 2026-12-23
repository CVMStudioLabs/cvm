FOR edge = 1 TO 4
    IF GPIO_TOGGLE(LED_GREEN) THEN
        PRINT "LED on"
    ELSE
        PRINT "LED off"
    END IF
    DELAY_MS 250
NEXT edge
