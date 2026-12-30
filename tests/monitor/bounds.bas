' Invalid subscripts must halt the guest without stopping the monitor.
FUNCTION main()
    DIM a(1)
    DIM i = 2
    a(i) = 42
    RETURN 99
END FUNCTION
