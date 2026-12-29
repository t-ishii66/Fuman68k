"""Original bounded native-SCSI boot HDS generator. No firmware/system donor."""
from pathlib import Path
import argparse,os,struct,tempfile
DEVICE_BYTES=16*1024*1024
PARTITION=32*1024
VOLUME_BYTES=1232*1024

def render(ipl:bytes,volume:bytes)->bytes:
    if len(ipl)!=1024 or ipl[0]!=0x60:
        raise ValueError('expected original 1024-byte HDD IPL')
    if len(volume)!=VOLUME_BYTES or volume[32:36]!=b'FB01':
        raise ValueError('expected original Fuman boot filesystem')
    if (struct.unpack_from('<H',volume,11)[0],volume[13],struct.unpack_from('<H',volume,14)[0],volume[16],struct.unpack_from('<H',volume,17)[0],struct.unpack_from('<H',volume,19)[0],struct.unpack_from('<H',volume,22)[0])!=(1024,1,1,2,192,1232,2):
        raise ValueError('unsupported boot geometry')
    entry=volume[5*1024:5*1024+32]
    if entry[:11]!=b'FUMAN   SYS' or struct.unpack_from('<HI',entry,26)!=(2,136*1024):
        raise ValueError('missing fixed original kernel slot')
    fat=volume[1024:3072]
    if fat!=volume[3072:5120]:raise ValueError('FAT mirrors differ')
    for cluster in range(2,138):
        offset=cluster+cluster//2;n=int.from_bytes(fat[offset:offset+2],'little');n=(n>>4 if cluster&1 else n)&4095
        if n!=(cluster+1 if cluster<137 else 4095):raise ValueError('noncontiguous kernel slot')
    raw=bytearray(DEVICE_BYTES)
    raw[:8]=b'X68SCSI1';struct.pack_into('>HI',raw,8,512,DEVICE_BYTES//512);raw[14]=1
    raw[16:24]=b'FUMANBOT';raw[24:56]=b'Fuman68k native FAT12 boot v1'.ljust(32)
    raw[1024:2048]=ipl;raw[2048:2052]=b'X68K';struct.pack_into('>III',raw,2052,DEVICE_BYTES//1024,DEVICE_BYTES//1024,DEVICE_BYTES//1024)
    raw[2064:2072]=b'Human68k';struct.pack_into('>II',raw,2072,0x02000020,1232)
    raw[PARTITION:PARTITION+VOLUME_BYTES]=volume
    raw[-32:]=b'FUMANBOOT-END-GUARD'.ljust(32,b'\0')
    if len(raw)!=DEVICE_BYTES:raise ValueError('image size changed')
    return bytes(raw)

def update(ipl:Path,volume:Path,output:Path):
    if output.resolve() in (ipl.resolve(),volume.resolve()):raise ValueError('output is an input')
    if output.exists() or output.is_symlink():raise FileExistsError(output)
    data=render(ipl.read_bytes(),volume.read_bytes());output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=output.parent,prefix='.hds-',delete=False) as stream:
        temporary=Path(stream.name)
        try:
            stream.write(data);stream.flush();os.fsync(stream.fileno());os.link(temporary,output)
        finally:temporary.unlink(missing_ok=True)
    print(f'{output}: native SCSI boot HDS, {len(data)} bytes, bounded FAT12 volume {VOLUME_BYTES} bytes')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('ipl','volume','output'):parser.add_argument(name,type=Path)
    args=parser.parse_args();update(args.ipl,args.volume,args.output)
