import hashlib
from pathlib import Path
root=Path(__file__).resolve().parent
data=(root/'gow-original').read_bytes()
assert hashlib.sha256(data).hexdigest()=='957345a03b5ff196184f60beae6abe21fda5c669ba97bd49f04f5a7d4dbd41e7'
offset=0x1fdc64
assert data[offset:offset+9]==b'Mali-G31\0'
modified=bytearray(data)
modified[offset:offset+9]=b'Mali-G52\0'
(root/'gow-g52-experimental').write_bytes(modified)
print('Experimental family selection only; existing built-in G31 proof references DO NOT validate G52.')
print(hashlib.sha256(modified).hexdigest())
