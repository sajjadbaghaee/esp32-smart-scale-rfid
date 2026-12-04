"""Check tracked/exported source for common private-material mistakes (not a full secret scanner)."""
from pathlib import Path
import re
import subprocess
root = Path(__file__).resolve().parents[1]
if (root / '.git').exists():
    paths = [root / p for p in subprocess.check_output(['git','ls-files','-z'], cwd=root).decode().split('\0') if p]
else:
    paths = [p for p in root.rglob('*') if p.is_file() and not any(x in {'.pio','.git','.vscode','__pycache__'} for x in p.relative_to(root).parts)]
errors=[]
for p in paths:
    if not p.exists(): continue
    rel=p.relative_to(root)
    if p.name=='Secrets.h' or p.suffix.lower() in {'.pem','.key','.crt','.cer','.pfx','.p12','.bin','.elf','.zip','.log'}:
        errors.append(f'Private/generated file: {rel}'); continue
    if p.name==Path(__file__).name: continue
    s=p.read_text(errors='replace')
    if re.search(r'-----BEGIN (?:RSA |EC |OPENSSH |ENCRYPTED )?PRIVATE KEY-----',s): errors.append(f'Private key marker: {rel}')
    if re.search(r'\b(?:ghp_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{30,}|AKIA[A-Z0-9]{16})\b',s): errors.append(f'Possible token: {rel}')
if errors: raise SystemExit('\n'.join(errors))
print('Public export checks passed (limited heuristic scan).')
