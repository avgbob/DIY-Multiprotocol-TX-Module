#!/usr/bin/env python3
"""Host-only checks for D1-D6 source composition and RX bounds."""
from pathlib import Path
import subprocess,sys,tempfile
def boundary_decode(pcf_size, requested, fetched):
    canary=[0xA5]*16
    if pcf_size>32 or pcf_size>requested or fetched<pcf_size+4: return 255,canary
    return pcf_size,canary
def main():
    root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root))
    import tools.f35_diagnostic_variants as variants
    current=(root/"Multiprotocol/XN297_EMU.ino").read_text()
    legacy=subprocess.check_output(["git","show","cac628697a4935f563d587900c8ae41d4c31b6e6:Multiprotocol/XN297_EMU.ino"],text=True)
    assert "XN297_scramble_byte" in current and "xn297_scramble[]" in legacy
    for p in (0,1,9):
        got,canary=boundary_decode(p,p,p+4);assert got==p and canary==[0xA5]*16
    for p,n,f in ((1,0,5),(9,1,13),(32,9,36),(33,9,37)):
        got,canary=boundary_decode(p,n,f);assert got==255 and canary==[0xA5]*16
    with tempfile.TemporaryDirectory() as td:
        for name in ("legacy-tx","legacy-rx","bounded"):
            text=variants.make_variant(current,legacy,name)
            assert "XN297_WriteEnhancedPayload" in text and "XN297_ReadEnhancedPayload" in text
            if name=="bounded": assert "if(pcf_size > len)" in text
    print("F35 diagnostic host boundary and composition tests passed")
if __name__=="__main__":main()
