SECTION_PROLOGUE(actlog_const_area,,SUBALIGN(4))
{
    _actlog_const_list_start = .;
    KEEP(*(SORT_BY_NAME(._actlog_const.static.*)))
    _actlog_const_list_end = .;
}GROUP_LINK_IN(ROMABLE_REGION)