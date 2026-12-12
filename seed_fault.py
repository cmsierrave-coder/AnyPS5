import subprocess, pathlib, hashlib
P=pathlib.Path
root=P('fixture')
root.mkdir()
(root/'CMakeLists.txt').write_text('cmake_minimum_required(VERSION 3.20)\nproject(seed NONE)\n')
file=P('preload.cmake')
good=b'set(TEST TRUE CACHE INTERNAL "probe")\n'
digest=hashlib.sha256(good).digest()
for name,data in [('missing',None),('empty',b''),('invalid',b'set('),('valid',good),('truncated',good[:0]),('modified',good.replace(b'TRUE',b'FALSE'))]:
    if data is not None: file.write_bytes(data)
    use=file.exists() and file.stat().st_size>0 and hashlib.sha256(file.read_bytes()).digest()==digest
    assert use==(name=='valid')
    for mode in ('before','guarded'):
        r=subprocess.run(['cmake','-S','fixture','-B','out-'+name+mode]+(['-C',str(file)] if mode=='before' or use else []))
        print('Evidence',name,mode,r.returncode)
        if mode=='guarded':assert r.returncode==0
