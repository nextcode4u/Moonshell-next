import base64
import struct

def be(n):
    return struct.pack(">I",n)

def tagged(data):
    return struct.pack("<I",len(data))+data

def page(packet,seq):
    return b"OggS"+bytes(10)+struct.pack("<II",1,seq)+bytes(4)+bytes([1+len(packet)//255]+[255]*(len(packet)//255)+[len(packet)%255])+packet

pic=be(3)+bytes(24)+be(4)+b"abcd"
tags=[b"ALBUMARTIST=Compilation",b"DATE=2026-09-12",b"TRACKNUMBER=07/10",b"DISCNUMBER=2",b"TITLE=Test",b"ALBUM=Album",b"artist=Abc",b"Genre=Rock",b"REPLAYGAIN_TRACK_GAIN=-6.02 dB",b"REPLAYGAIN_ALBUM_GAIN=6 dB",b"REPLAYGAIN_ALBUM_PEAK=0.80"]
def block():
    return bytes(4)+struct.pack("<I",len(tags))+b"".join(map(tagged,tags))
with open("tags.flac","wb") as f:
    f.write(b"fLaC"+be((4<<24)|len(block()))+block()+be((134<<24)|len(pic))+pic)
tags.append(b"METADATA_BLOCK_PICTURE="+base64.b64encode(pic))
for ext,start,head in [("ogg",b"\x01vorbis",b"\x03vorbis"),("opus",b"OpusHead",b"OpusTags")]:
    with open("tags."+ext,"wb") as f:
        f.write(page(start,0)+page(head+block(),1))
