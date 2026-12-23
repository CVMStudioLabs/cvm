' Read the first line of this working copy's manifest.
IF FILEOPEN(1, "project.json", "r") THEN
    PRINT "First line: "; READLINE$(1)
    closed = FILECLOSE(1)
ELSE
    PRINT "Cannot read project.json. Check host file access."
END IF
