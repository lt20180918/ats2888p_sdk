
SECTION_PROLOGUE(actlog_fmt,0xF0000000 (INFO),)
{
    /*
    explicitly define this symbol, in case the linker doesn't auto-define it
    */
    __start_actlog_fmt = ABSOLUTE(.);
    KEEP(*(*.actlog_fmt_hdr))
    KEEP(*(actlog_fmt))
}

