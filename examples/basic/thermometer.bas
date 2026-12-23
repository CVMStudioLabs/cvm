sample = TMP102_READ()
IF sample = TMP102_ERROR THEN
    PRINT "Check the TMP102 connection"
ELSE
    PRINT "Temperature: "; CFIX(sample) / 16; " C"
END IF
