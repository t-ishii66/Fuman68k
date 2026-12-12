/* Public function-key expansion. Definition bytes are independent OS state. */
#ifndef FUMAN_FUNCTION_QUEUE_H
#define FUMAN_FUNCTION_QUEUE_H
struct function_queue {unsigned char bytes[32];unsigned position,length;};
static void function_queue_clear(struct function_queue *q){q->position=q->length=0;}
static int function_queue_peek(const struct function_queue *q)
{return q->position<q->length?q->bytes[q->position]:-1;}
static int function_queue_pop(struct function_queue *q)
{int c=function_queue_peek(q);if(c>=0)++q->position;return c;}
static int function_queue_start(struct function_queue *q,unsigned raw,unsigned shift,
    const unsigned char *definitions)
{
    static const unsigned char edit_scans[]={0x38,0x39,0x5e,0x37,0x3c,0x3b,0x3d,0x3e,0x3f,0x54,0x36,0x3a};
    unsigned scan=(raw>>8)&255U,offset,i,limit;
    if(raw&255U)return 0;
    if(scan>=0x63&&scan<=0x6c){
        offset=(scan-0x63+((shift&1U)?10U:0U))*32U;
        limit=32;i=definitions[offset]==254?8U:0U;
    }else{
        offset=640;
        for(i=0;i<12;++i){if(scan==edit_scans[i])break;offset+=6;}
        if(i==12)return 0;
        limit=6;i=0;
    }
    function_queue_clear(q);
    while(i<limit && definitions[offset+i])q->bytes[q->length++]=definitions[offset+i++];
    return 1;
}
#endif
