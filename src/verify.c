/* Independent DOS VERIFY state. Public getters preserve the entire word. */
unsigned short disk_verify_setting;
int dos_verify(unsigned requested)
{
    disk_verify_setting=(unsigned short)requested;
    return 0; /* setter D0 has no public meaning */
}
int dos_verifyg(void) { return (int)disk_verify_setting; }
