"""Read-only provenance check for the diagnostic ZIP supplied with Duet."""
import sys, zipfile, json, hashlib, subprocess
from pathlib import Path
kit=Path(sys.argv[1])
assert hashlib.sha256(kit.read_bytes()).hexdigest()=='f54ea7c756e746672a08a40c8fd2fb682d4ce18fb35ca80ca3a94541f10bb372'
with zipfile.ZipFile(kit) as z:
    top='P51-V13-Diagnostic/'
    for line in z.read(top+'SHA256SUMS.txt').decode().splitlines():
        h,path=line.split(None,1)
        assert hashlib.sha256(z.read(top+path)).hexdigest()==h
    print('firmware source members',[n for n in z.namelist() if n.lower().endswith(('.ino','.cpp','.h','.c'))])
    meta=json.loads(z.read(top+'firmware/stock-handshake.json'))
    for key in ('variant','v13_commit','source_sha256','diagnostic_sha256','sha256'):
        print(key,meta[key])
    assert hashlib.sha256(z.read(top+'firmware/P51_V13_STOCK_HANDSHAKE_AETR.bin')).hexdigest()==meta['sha256']
    subprocess.run(['git','diff','--exit-code',meta['v13_commit'],'0030585a9302fcad39c986c70af89b88bbd3eb58','--','../../Multiprotocol'],check=True)
# Inspect the compiled callback without executing images. Offsets are file
# offsets, pinned to this exact diagnostic kit. GNU Arm objdump 2.32.
if len(sys.argv)>2:
    import tempfile
    objdump=sys.argv[2]
    with zipfile.ZipFile(kit) as z, tempfile.TemporaryDirectory() as td:
        for filename in ['stock-handshake','generated','stock-id','confirm-listen']:
            variant=filename.upper().replace('-','_')
            binary='P51_V13_'+variant+'_AETR.bin'
            raw=z.read(top+'firmware/'+binary)
            data=z.read(top+'firmware/'+filename+'.json')
            assert hashlib.sha256(raw).hexdigest()==json.loads(data)['sha256']
            if len(sys.argv)>3:
                for name,contents in [(binary,raw),(filename+'.json',data)]:
                    assert any(f.read_bytes()==contents for f in Path(sys.argv[3]).rglob(name))
            print(variant,hashlib.sha256(raw).hexdigest())
            if variant not in ('STOCK_HANDSHAKE','GENERATED'):continue
            f=Path(td)/binary
            f.write_bytes(raw)
            lines=subprocess.check_output([objdump,'-D','-b','binary','-marm','-Mforce-thumb',f],text=True)
            lookup={l.split(':')[0].strip():l for l in lines.splitlines() if ':' in l}
            checks={'323c':'r0, #100','3236':'r2, #14','3262':'r0, #161'} if variant=='GENERATED' else {
                '3150':'r0, #15910','3170':'r0, #160','31d2':'r0, #3970',
                '31ee':'r0, #700','3240':'r6, 0x3282','3250':'r3, #1',
                '3256':'r3, 0x327c','3258':'r3, #3','325a':'r2, #14',
                '326a':'r3, #15909','3270':'0x32b0','3294':'r1, #2',
                '329e':'r1, [r7, #0]','32ae':'0x326a','32b0':'r0, r0, #15872',
                '32b4':'r0, #38','32ca':'r0, #161','32cc':'0x1e74',
                '32e4':'r3, #1','32ec':'0x3150','32f0':'0x3146',
                '34b8':'r3, #3969','34c2':'r0, r0, #3968','34c6':'r0, #2',
                '34c8':'0x31ce','31ca':'r2, [r6, #0]','31cc':'r0, r0, r2',
                '325c':'r3, [r4, #0]','3266':'r0, [r8]','327c':'r3, #0',
                '3280':'0x3262','32aa':'r0, [r9]','32b6':'0x31ce'}
            for off,expected in checks.items():
                ins=' '.join(lookup[off].split(';')[0].split()[1:])
                assert ins.endswith(expected),ins
                print(off,ins)
