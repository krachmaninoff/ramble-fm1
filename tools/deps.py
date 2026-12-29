"""Fetch board sources only into build/. Never changes the project worktree."""
import subprocess
from pathlib import Path
pins=[('fm1-base','charlesvestal/fm1-base','866a9008dd8782e75dfed58e2577154357c6cc44'),
      ('fm1-base/bsp','hugelton/felucca-bsp','c29b16931fa017a0ec4ede14c96d4176b1fa294f'),
      ('m-flasher','jvitkauskas/m-flasher','018e3de02f7395f576a5b49f183102e045d09535')]
if __name__=='__main__':
    Path('build').mkdir(exist_ok=True)
    for folder,repo,rev in pins:
        dst=Path('build')/folder
        cmd=['git','-C',dst]
        if not (dst/'.git').exists():
            subprocess.run(['git','clone','--filter=blob:none','--no-checkout','https://github.com/'+repo+'.git',dst],check=True)
            subprocess.run([*cmd,'checkout','--detach',rev],check=True)
        if subprocess.check_output([*cmd,'rev-parse','HEAD'],text=True).strip()!=rev:raise SystemExit(folder+' revision mismatch')
