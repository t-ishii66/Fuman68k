"""Insert an ASCII 8.3 host tree into an existing FAT12 image, atomically in memory.
Original Fuman68k packaging utility, MIT. Existing names are never overwritten.
"""
from pathlib import Path
import os
import stat
import struct
from mkxdf128 import KERNEL_SECTORS


def _name(name):
    parts = name.upper().split('.')
    if (not name.isascii() or len(parts) not in (1, 2) or
            not 1 <= len(parts[0]) <= 8 or
            (len(parts) == 2 and not 1 <= len(parts[1]) <= 3) or
            any(c not in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-' for p in parts for c in p)):
        raise ValueError('unsafe or non-8.3 name: ' + name)
    return (parts[0].ljust(8) + (parts[1] if len(parts) == 2 else '').ljust(3)).encode('ascii')


def add_tree(image: bytes, folder: Path, *, data_disk: bool = False) -> tuple[bytes, dict]:
    """Return new image and capacity statistics; failures never change input.

    Duplicate names, including existing directories, are rejected. Statistics
    describe allocated data-cluster bytes (not boot/FAT/root overhead).
    """
    if type(data_disk) is not bool:
        raise ValueError('data_disk must be boolean')
    if not isinstance(image, bytes) or len(image) < 512:
        raise ValueError('expected immutable FAT12 image bytes')
    sector = int.from_bytes(image[11:13], 'little')
    spc, fats = image[13], image[16]
    reserved, roots, total, fatsecs = (int.from_bytes(image[o:o+2], 'little') for o in (14,17,19,22))
    if not total:
        total = int.from_bytes(image[32:36], 'little')
    if (sector not in (512,1024,2048,4096) or not spc or spc & (spc-1) or
            not reserved or fats < 1 or not roots or not fatsecs or total*sector != len(image)):
        raise ValueError('invalid FAT12 geometry')
    rootstart = (reserved + fats*fatsecs)*sector
    datastart = rootstart + ((roots*32+sector-1)//sector)*sector
    clusterbytes = sector*spc
    count = (len(image)-datastart)//clusterbytes
    if not 1 <= count < 4085 or (count+2)*3//2+1 > fatsecs*sector:
        raise ValueError('invalid FAT12 cluster range')
    fat = bytearray(image[reserved*sector:(reserved+fatsecs)*sector])
    if any(image[(reserved+i*fatsecs)*sector:(reserved+(i+1)*fatsecs)*sector] != fat for i in range(fats)):
        raise ValueError('FAT mirrors differ')
    def get(c):
        p=c+c//2;v=int.from_bytes(fat[p:p+2],'little')
        return (v>>4 if c&1 else v)&0xfff
    def chain(first):
        out=[];seen=set();c=first
        while c:
            if not 2 <= c < count+2 or c in seen:
                raise ValueError('invalid existing cluster chain')
            seen.add(c);out.append(c);n=get(c)
            if n>=0xff8:return out
            if n<2 or n==0xff7:raise ValueError('broken existing cluster chain')
            c=n
        return out
    def at(c):return datastart+(c-2)*clusterbytes
    def entries(offsets):
        result=[]
        for off in offsets:
            e=image[off:off+32]
            if not e[0]:break
            if e[0]!=0xe5:result.append((off,e))
        return result
    rootoff=list(range(rootstart,rootstart+roots*32,32))
    existing=entries(rootoff);names=set();owned=set()
    def validate(items):
        local=set()
        for off,e in items:
            if e[:11] in (b'.          ',b'..         '):continue
            key=e[:11].upper()
            if key in local or e[11]==0x0f:raise ValueError('duplicate or unsupported existing entry')
            local.add(key)
            if e[11]&8:continue
            first,size=struct.unpack_from('<HI',e,26);cs=chain(first)
            if (size and len(cs)*clusterbytes<size) or (e[11]&16 and not cs):
                raise ValueError('invalid existing file size')
            if owned.intersection(cs):raise ValueError('cross-linked existing clusters')
            owned.update(cs)
            if e[11]&16:validate(entries([at(c)+i for c in cs for i in range(0,clusterbytes,32)]))
        return local
    names=validate(existing)
    # A tree insertion must never relocate or change the reserved loader slot.
    kernel=[e for _,e in existing if e[:11]==b'FUMAN   SYS']
    if data_disk:
        if image[:2]!=b'\0\0' or image[2:10]!=b'FUMANDAT' or kernel:
            raise ValueError('expected original non-bootable FUMANDAT data disk')
    elif len(kernel)!=1 or struct.unpack_from('<I',kernel[0],28)[0]!=KERNEL_SECTORS*1024 or chain(struct.unpack_from('<H',kernel[0],26)[0])!=list(range(2,2+KERNEL_SECTORS)):
        raise ValueError(f'expected fixed {KERNEL_SECTORS}-sector FUMAN.SYS chain')
    free=[c for c in range(2,count+2) if get(c)==0]
    limit=len(free)*clusterbytes;needed=0;filecount=0;dircount=0
    def scan(path):
        nonlocal needed,filecount,dircount
        st=path.lstat()
        if not stat.S_ISDIR(st.st_mode):raise ValueError('tree root must be a real directory')
        nodes=[];seen=set()
        for entry in sorted(os.scandir(path),key=lambda e:e.name):
            key=_name(entry.name)
            if key in seen:raise ValueError('case-insensitive duplicate: '+entry.name)
            seen.add(key);s=entry.stat(follow_symlinks=False)
            if stat.S_ISDIR(s.st_mode):
                children=scan(Path(entry.path));n=max(1,((len(children)+2)*32+clusterbytes-1)//clusterbytes)
                needed+=n;dircount+=1;node=[key,children,None,n]
            elif stat.S_ISREG(s.st_mode):
                n=(s.st_size+clusterbytes-1)//clusterbytes;needed+=n;filecount+=1
                if needed*clusterbytes>limit:raise ValueError(f'tree capacity exceeded: need at least {needed*clusterbytes} bytes; available {limit} bytes')
                # Refuse symlink races between enumeration and file open.
                fd=os.open(entry.path,os.O_RDONLY|getattr(os,'O_NOFOLLOW',0))
                with os.fdopen(fd,'rb') as f:
                    now=os.fstat(f.fileno())
                    if not stat.S_ISREG(now.st_mode) or (now.st_dev,now.st_ino,now.st_size)!=(s.st_dev,s.st_ino,s.st_size):raise ValueError('host file changed')
                    data=f.read(s.st_size+1)
                if len(data)!=s.st_size:raise ValueError('host file changed size')
                node=[key,None,data,n]
            else:raise ValueError('symlink or nonregular tree member: '+entry.name)
            nodes.append(node)
            if needed*clusterbytes>limit:raise ValueError(f'tree capacity exceeded: need at least {needed*clusterbytes} bytes; available {limit} bytes')
        return nodes
    nodes=scan(Path(folder));slots=[];ended=False
    for off in rootoff:
        if image[off]==0:ended=True
        if ended or image[off]==0xe5:slots.append(off)
    if len(nodes)>len(slots):raise ValueError('root directory entries exhausted')
    if any(n[0] in names for n in nodes):raise ValueError('existing case-insensitive root name')
    if needed>len(free):raise ValueError(f'tree capacity exceeded: need at least {needed*clusterbytes} bytes; available {limit} bytes')
    disk=bytearray(image);cursor=0
    def setfat(c,value):
        p=c+c//2;v=int.from_bytes(fat[p:p+2],'little');v=((v&15)|(value<<4)) if c&1 else ((v&0xf000)|value);fat[p:p+2]=v.to_bytes(2,'little')
    def allocate(n):
        nonlocal cursor
        cs=free[cursor:cursor+n];cursor+=n
        for i,c in enumerate(cs):setfat(c,cs[i+1] if i+1<n else 0xfff);disk[at(c):at(c)+clusterbytes]=bytes(clusterbytes)
        return cs
    def entry(key,first,size,directory=False):
        e=bytearray(32);e[:11]=key;e[11]=16 if directory else 32
        struct.pack_into('<H',e,24,((2026-1980)<<9)|(1<<5)|1)
        struct.pack_into('<HI',e,26,first,size);return e
    def put(node,parent):
        key,children,data,n=node;cs=allocate(n);first=cs[0] if cs else 0
        if children is None:
            for i,c in enumerate(cs):chunk=data[i*clusterbytes:(i+1)*clusterbytes];disk[at(c):at(c)+len(chunk)]=chunk
            return entry(key,first,len(data))
        offsets=[at(c)+i for c in cs for i in range(0,clusterbytes,32)]
        disk[offsets[0]:offsets[0]+32]=entry(b'.          ',first,0,True)
        disk[offsets[1]:offsets[1]+32]=entry(b'..         ',parent,0,True)
        for off,child in zip(offsets[2:],children):disk[off:off+32]=put(child,first)
        return entry(key,first,0,True)
    for off,node in zip(slots,nodes):disk[off:off+32]=put(node,0)
    # Preserve a directory end marker when appending beyond the old logical end.
    if nodes:
        last=slots[len(nodes)-1]
        if any(image[o]==0 for o in rootoff if o<=last) and last+32<rootstart+roots*32:disk[last+32]=0
    for i in range(fats):start=(reserved+i*fatsecs)*sector;disk[start:start+len(fat)]=fat
    return bytes(disk),dict(free_bytes=(len(free)-needed)*clusterbytes,used_bytes=(count-len(free)+needed)*clusterbytes,addedfiles=filecount,added_dirs=dircount,added_bytes=needed*clusterbytes)
