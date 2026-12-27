from pathlib import Path
import os,struct
from cryptography.hazmat.primitives import serialization as s, hashes
from cryptography.hazmat.primitives.asymmetric import rsa,padding
p=Path(os.environ['LOCALAPPDATA'])/'ServerStartOTA'/'sign.pem'
p.parent.mkdir(exist_ok=True)
if not Path('src/key.h').exists() and not p.exists():
 k=rsa.generate_private_key(65537,2048)
 with p.open('xb') as f:f.write(k.private_bytes(s.Encoding.PEM,s.PrivateFormat.PKCS8,s.NoEncryption()))
k=s.load_pem_private_key(p.read_bytes(),None)
header='static const char KEY[] PROGMEM = R"KEY('+k.public_key().public_bytes(s.Encoding.PEM,s.PublicFormat.SubjectPublicKeyInfo).decode()+')KEY";\n'
h=Path('src/key.h')
if not h.exists():h.write_text(header)
if h.read_text()!=header:raise ValueError('Key mismatch')
b=Path('.pio/build/esp/firmware.bin')
if b.exists() and not Path('src/provision.h').exists():
 v=struct.pack('<I',int(Path('src/version.h').read_text().split()[-1]))
 data=b.read_bytes()
 if len(data)>471040:raise ValueError('Too large')
 Path('update.bin').write_bytes(v+k.sign(v+data,padding.PKCS1v15(),hashes.SHA256())+data)


