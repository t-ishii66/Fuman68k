/* Public physical function-key row; B_PUTMES leaves the cursor unchanged. */
#ifndef FUMAN_FUNCTION_ROW_H
#define FUMAN_FUNCTION_ROW_H
static void function_row_draw(unsigned mode,unsigned columns,const unsigned char *definitions,
    void (*put)(unsigned,unsigned,unsigned,unsigned,const char *))
{
    unsigned i,j,stride=columns>=96?9U:6U,width=stride-1U,x=2;
    char label[9];
    put(3,0,31,127,"");
    if(mode>=2)return;
    put(3,0,31,0,mode==1?"*":" ");
    if(width>8)width=8;
    for(i=0;i<10;++i){
        const unsigned char *p=definitions+(i+(mode==1?10U:0U))*32U;
        unsigned start=p[0]==254?1U:0U;
        label[0]=' ';
        for(j=1;j<width;++j)label[j]=' ';
        for(j=1;j<width && p[start+j-1];++j)label[j]=(char)p[start+j-1];
        label[width]=0;
        put(11,x,31,width-1,label);
        x=i==4?(columns>=96?50U:33U):x+stride;
    }
}
#endif
