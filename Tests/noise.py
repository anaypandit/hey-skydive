from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os,sys
import subprocess
# Run in .build after generating the original six voices with Tests/run.sh --stream.
if not Path('aircheck').exists(): sys.exit("Run Tests/run.sh --stream first")
Path('reliability').mkdir(exist_ok=True)
voices=['Aman' ,'Moira','Tara','Tessa','Reed (English (US))','Sandy (English (US))','Shelley (English (UK))','Rocko (English (UK))']
def render(pair):
 v,t=pair
 s,r=t
 path=Path('reliability') / f'{v.split()[0]}{r}-{s}.wav'
 if path.exists() and path.stat().st_size>5000:return
 subprocess.run(['say','-v',v,'-r',str(r),'-o',str(path),'--file-format=WAVE','--data-format=LEI16@16000',s],check=True)
with ThreadPoolExecutor(3) as pool:
 list(pool.map(render,[(v,t) for t in [('Hey Skydive',180),('Hey Skydive',140),('Hey Skydive',210),('Hey sky drive',180),('Hey sky',180),('Skydive',180),('Hey skype',180),('Hey sky blue',180),('Okay, I will try',180),('Thanks guys',180),('Skydiving',180),('Hey sky time',180),('Hey Scotty',180),('Hey guy',180),('Hi Sky',180)] for v in voices]))

audio = sorted(str(p) for folder in ['aircheck','reliability'] for p in Path(folder).glob('*.wav'))
positives = [name for name in audio if name.endswith('-Hey Skydive.wav')]
negatives = [name for name in audio if not name.endswith('-Hey Skydive.wav')]
if len(positives)!=42 or len(negatives)!=156:
    sys.exit("Incomplete or unexpected clip set")
failed = False
for mode in range(4):
    clips = [positives,negatives] if mode<2 else [positives]
    for group in clips:
        result = subprocess.run(['./noise-test',str(mode),*group])
        failed |= result.returncode != 0
sys.exit(int(failed))
