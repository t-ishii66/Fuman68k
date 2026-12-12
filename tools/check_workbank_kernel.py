"""Check actual own ELF sections, load bytes, and explicitly cleared workbank BSS placement."""
from pathlib import Path
import argparse,re

def check(symbol_file,section_file,binary_file):
 root=Path(__file__).resolve().parents[1]
 layout={n:int(v,16) for n,v in re.findall(r'^#define (FUMAN_\w+) (0x[0-9a-fA-F]+)UL$',(root/'src/layout.h').read_text(),re.M)}
 sections={};lines=section_file.read_text().splitlines()
 for i,line in enumerate(lines):
  m=re.match(r'\s*\d+\s+(\.\S+)\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+2\*\*(\d+)',line)
  if m:sections[m[1]]=dict(size=int(m[2],16),vma=int(m[3],16),lma=int(m[4],16),flags=lines[i+1].strip())
 symbols={}
 for line in symbol_file.read_text().splitlines():
  f=line.split()
  if len(f)==3 and re.fullmatch('[0-9a-fA-F]+',f[0]):symbols[f[2]]=int(f[0],16)
 base=layout['FUMAN_KERNEL_BASE'];limit=layout['FUMAN_ROOT_BASE'];loaded=[]
 assert sections['.text']['vma']==symbols['_start']==base
 for name,s in sections.items():
  if 'ALLOC' not in s['flags']:continue
  assert name in ('.text','.rodata','.data','.bss'),('unexpected allocated section',name)
  assert s['vma']==s['lma'] and s['vma']%2==0,(name,s)
  if 'LOAD' in s['flags']:loaded.append((s['vma'],s['vma']+s['size']))
 assert loaded;loaded.sort()
 for a,b in zip(loaded,loaded[1:]):assert a[1]<=b[0],('overlapping loaded sections',a,b)
 end=max(e for _,e in loaded);bss=sections['.bss'];start=(end+3)&~3
 assert bss['vma']==symbols['__bss_start']==symbols['_edata']==start,('noncompact BSS gap',hex(end),hex(bss['vma']))
 assert symbols['_end']==bss['vma']+bss['size']<=limit
 assert 'LOAD' not in bss['flags'] and 'CONTENTS' not in bss['flags']
 assert len(binary_file.read_bytes())==end-base,('binary length differs from loaded sections',binary_file)
 assert end<=base+layout['FUMAN_KERNEL_BYTES']<=limit
 assert end<=start<=symbols['_end']<=limit
 assert base<=symbols['bss_clear_begin']<symbols['bss_clear_end']<end
 assert start%4==0 and symbols['_end']%4==0
 print('PASS compact own ELF: loaded=%d bss=%d explicit BSS clear markers present, root headroom=%d' %(end-base,bss['size'],limit-symbols['_end']))

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('symbols',type=Path);p.add_argument('sections',type=Path);p.add_argument('binary',type=Path);a=p.parse_args();check(a.symbols,a.sections,a.binary)
