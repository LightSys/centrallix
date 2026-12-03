$Version=2$
NoFiletype "application/filespec"
    {
    // General parameters, with the filetype taken from the extension.
    header_row = no;
    header_has_titles = no;
    key_is_rowid = yes;

    // Column specifications.
    id "filespec/column" { type = integer; id = 1; }
    val "filespec/column" { type = string; id = 2; }
    }
