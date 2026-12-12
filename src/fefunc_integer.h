/* Independent modulo-2^32 arithmetic. FE ABI/CCR binding is separate. */
#ifndef FUMAN_FEFUNC_INTEGER_H
#define FUMAN_FEFUNC_INTEGER_H
typedef unsigned fe_u32;
typedef char fe_word_is_32[(sizeof(fe_u32)==4)?1:-1];
struct fe_division { fe_u32 quotient,remainder;unsigned overflow; };
static inline fe_u32 fe_multiply(fe_u32 a,fe_u32 b)
{
 fe_u32 product=0;unsigned i;
 for(i=0;i<32;++i){if(b&1U)product+=a;a<<=1;b>>=1;}
 return product;
}
/* On a zero denominator leave the caller-owned result unchanged. */
static inline int fe_divide_unsigned(fe_u32 numerator,fe_u32 denominator,
 struct fe_division *result)
{
 fe_u32 q=0,r=0,carry;unsigned bit=32;
 if(!denominator)return 1;
 while(bit){--bit;carry=r>>31;r=(r<<1)|((numerator>>bit)&1U);
  if(carry||r>=denominator){r-=denominator;q|=1U<<bit;}}
 result->quotient=q;result->remainder=r;result->overflow=0;return 0;
}
/* Arguments/results are signed two's-complement bit patterns, never C signed
 * division. INT_MIN/-1 has wrapped quotient bits and an explicit overflow flag. */
static inline int fe_divide_signed(fe_u32 numerator,fe_u32 denominator,
 struct fe_division *result)
{
 fe_u32 a=(numerator>>31)?0U-numerator:numerator;
 fe_u32 b=(denominator>>31)?0U-denominator:denominator;
 struct fe_division value;
 if(fe_divide_unsigned(a,b,&value))return 1;
 if((numerator^denominator)>>31)value.quotient=0U-value.quotient;
 if(numerator>>31)value.remainder=0U-value.remainder;
 value.overflow=numerator==0x80000000U && denominator==0xffffffffU;
 result->quotient=value.quotient;result->remainder=value.remainder;
 result->overflow=value.overflow;return 0;
}
#endif
