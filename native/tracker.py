"""Bind an XM module to its own separately stored PCM bank before conversion."""
import io
import struct
import wave
import numpy as np


def bind_bank(path, bank):
    data=bytearray(path.read_bytes())
    def word(pos):
        return struct.unpack_from('<H',data,pos)[0]
    def size(pos):
        return struct.unpack_from('<I',data,pos)[0]
    def label(pos):
        return data[pos:pos+22].decode('latin1').strip(' \0').lower()
    if not data.startswith(b'Extended Module: ') or word(58)!=0x104:
        raise ValueError('Expected FastTracker 2 XM 1.04')
    pos=60+size(60)
    for _ in range(word(70)):
        pos+=size(pos)+word(pos+7)
    for _ in range(word(72)):
        instrument=label(pos+4)
        count=word(pos+27)
        stride=size(pos+29) if count else 0
        pos+=size(pos)
        dest=pos+count*stride
        for j in range(count):
            header=pos+j*stride
            length=size(header)
            if not length:
                continue
            key=instrument+'_'+label(header+18)+'.wav'
            if not data[header+14]&16 or dest+length>len(data):
                raise ValueError('Unsupported sample format')
            with wave.open(io.BytesIO(bank[key]),'rb') as f:
                if f.getnchannels()!=1 or f.getsampwidth()!=2:
                    raise ValueError(key)
                pcm=f.readframes(length//2)
            if len(pcm)!=length:
                raise ValueError('Incomplete bank entry '+key)
            # XM stores 16-bit samples as little-endian differences.
            values=np.frombuffer(pcm,dtype='<i2')
            data[dest:dest+length]=np.diff(values,prepend=0).astype('<i2').tobytes()
            dest+=length
        pos=dest
    path.write_bytes(data)
