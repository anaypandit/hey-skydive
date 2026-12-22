# This pinned archive uses short, length-delimited SentencePiece entries.
from pathlib import Path
import sys,struct
src=Path(sys.argv[1])
model=(src/'bpe.model').read_bytes()
pos=0
for line in (src/'tokens.txt').read_text().splitlines():
    token,index=line.split()
    assert model[pos]==10 and model[pos+1]<128
    entry=model[pos+2:pos+2+model[pos+1]]
    pos+=2+len(entry)
    end=entry[1]+2
    assert entry[0]==10 and entry[2:end].decode()==token and entry[end]==21
    if int(index)>=3: print(token,struct.unpack_from('<f',entry,end+1)[0])
