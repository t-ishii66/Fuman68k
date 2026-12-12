/* Independent unassigned ASSIGN query, from public DOS observations. */
#ifndef FUMAN_ASSIGN_QUERY_H
#define FUMAN_ASSIGN_QUERY_H
static unsigned assign_drive_name(const char *name)
{
    unsigned c;
    if(!name || !name[0] || name[1]!=':' || name[2]) return 26;
    c=(unsigned char)name[0];
    if(c>='a' && c<='z') c-=32;
    return c>='A' && c<='Z' ? c-'A' : 26;
}
static int assign_query_unmapped(unsigned logical,const char *current,int exists,
    char *output)
{
    unsigned i,n=0;
    if(logical>=26 || !output || !current) return -14;
    while(n<61 && current[n]) ++n;
    if(n>60) return -13;
    output[0]=(char)('A'+logical);output[1]=':';output[2]='\\';
    for(i=0;i<=n;++i) output[i+3]=current[i];
    return exists ? 0x40 : 0;
}
#endif
