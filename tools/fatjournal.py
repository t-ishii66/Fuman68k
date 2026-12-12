"""Original FUMANJNL.SYS record codec; independent of Human private data."""
import struct
MAGIC=b'FUMANJ01'
NAME=b'FUMANJNLSYS'


def crc16(data):
    value=0xffff
    for byte in data:
        value^=byte<<8
        for _ in range(8):value=((value<<1)^(0x1021 if value&0x8000 else 0))&0xffff
    return value


def record(state=0,generation=0):
    assert state in (0,1)
    data=bytearray(1024);data[:8]=MAGIC;data[8:12]=bytes([state,state^255,1,0]);struct.pack_into('<I',data,12,generation)
    crc=crc16(data[:16]);struct.pack_into('<HH',data,16,crc,crc^65535)
    return bytes(data)


def decode(data):
    assert len(data)==1024 and data[:8]==MAGIC and data[8] in (0,1)
    assert data[9]==data[8]^255 and data[10:12]==b'\1\0'
    crc,inverse=struct.unpack_from('<HH',data,16);assert inverse==crc^65535 and crc==crc16(data[:16])
    return data[8],struct.unpack_from('<I',data,12)[0]
