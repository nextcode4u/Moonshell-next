"""Local parser fixtures. No note events and no instrument recordings."""
from pathlib import Path
from struct import pack


def chunk(name, data):
    return name + pack('<I', len(data)) + data


def bank():
    info = chunk(b'LIST', b'INFO' + chunk(b'ifil', pack('<HH', 2, 1)) +
                 chunk(b'isng', b'EMU8000\0') + chunk(b'INAM', b'Silent\0\0'))
    samples = chunk(b'LIST', b'sdta' + chunk(b'smpl', bytes(512)))
    presets = b''.join(pack('<20sHHHIII', name, 0, 0, i, 0, 0, 0)
                       for i, name in enumerate([b'Empty', b'EOP']))
    instruments = pack('<20sH20sH', b'Silence', 0, b'EOI', 1)
    bags = pack('<HHHH', 0, 0, 1, 0)
    headers = pack('<20sIIIIIBbHH', b'Zero', 0, 100, 10, 90, 16000, 60, 0, 0, 1) + bytes(46)
    tables = [(b'phdr', presets), (b'pbag', bags), (b'pmod', bytes(10)),
              (b'pgen', pack('<HHHH', 41, 0, 0, 0)), (b'inst', instruments),
              (b'ibag', bags), (b'imod', bytes(10)), (b'igen', pack('<HHHH', 53, 0, 0, 0)),
              (b'shdr', headers)]
    return chunk(b'RIFF', b'sfbk' + info + samples +
                 chunk(b'LIST', b'pdta' + b''.join(chunk(*t) for t in tables)))


Path('bank.sf2').write_bytes(bank())
# Two program changes and an end marker. No notes.
track = bytes.fromhex('00 c0 00 8f 00 c0 00 00 ff 2f 00')
Path('empty.mid').write_bytes(pack('>4sIHHH4sI', b'MThd', 6, 0, 1, 96, b'MTrk', len(track)) + track)
