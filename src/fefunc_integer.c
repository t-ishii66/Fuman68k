/* Independent integer FE binding for public GCC run-time client conventions.
 * Other FE functions and full Human CCR/overflow compatibility are unclaimed. */
#include "fefunc_integer.h"
static fe_u32 fe_stack_read(const unsigned char *p)
{return ((fe_u32)p[0]<<24)|((fe_u32)p[1]<<16)|((fe_u32)p[2]<<8)|p[3];}
/* Returns a carry request on zero divisor, without changing either operand.
 * The DOS bridge preserves the other saved CCR bits as a selected policy. */
unsigned fefunc_integer_stack(unsigned opcode,unsigned char *arguments)
{
 struct fe_division result;fe_u32 a,b,value;unsigned error;
 if(opcode!=0xfee0U && opcode!=0xfee1U && opcode!=0xfee2U && opcode!=0xfee4U && opcode!=0xfee5U)return 2;
 a=fe_stack_read(arguments);b=fe_stack_read(arguments+4);
 if(opcode==0xfee0U)value=fe_multiply(a,b);
 else {
  error=opcode>=0xfee4U?fe_divide_unsigned(a,b,&result):fe_divide_signed(a,b,&result);
  if(error)return 1;
  value=opcode==0xfee1U || opcode==0xfee4U?result.quotient:result.remainder;
 }
 arguments[0]=(unsigned char)(value>>24);
 arguments[1]=(unsigned char)(value>>16);
 arguments[2]=(unsigned char)(value>>8);
 arguments[3]=(unsigned char)value;
 return 0;
}
unsigned fefunc_clmod_stack(unsigned char *arguments)
{return fefunc_integer_stack(0xfee2U,arguments);}
