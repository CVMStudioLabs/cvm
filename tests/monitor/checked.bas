' An array needs the guest exit service even on the successful path.
FUNCTION main()
    DIM a(1)
    a(1) = 42
    RETURN a(1)
END FUNCTION
