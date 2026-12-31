#!/usr/bin/env python3
"""Fill the update-login tables into studio.src.html and write the finished page.
usage: build.py AUTH_JSON OUT_HTML   (needs node, to check the cipher)

AUTH_JSON is not in this repository. It holds the tables of JieLi's RCSP login:
hex strings S, k1, k2, magic, a list of hex strings M, and test vectors vec."""
import json, pathlib, subprocess, sys, tempfile
d = json.load(open(sys.argv[1]))
s = (pathlib.Path(__file__).parent / 'studio.src.html').read_text()
for k, v in dict(S=d['S'], K1=d['k1'], K2=d['k2'], M=''.join(d['M']), KEY=d['magic']).items():
    assert s.count('@@%s@@' % k) == 1
    s = s.replace('@@%s@@' % k, v)
js = s[s.index('const hex='):s.index('const same=')]
page = s[s.rindex('<script>') + 8:s.rindex('</script>')]
with tempfile.TemporaryDirectory() as t:
    t = pathlib.Path(t)
    (t / 'c.js').write_text(js + 'const v=' + json.dumps(d['vec']) + ';let bad=0;for(const [a,b] of v)'
        'if(Buffer.from(cipher(hex(a))).toString("hex")!==b)bad++;'
        'console.log("cipher vectors",v.length,"bad",bad);process.exit(bad?1:0)')
    subprocess.run(['node', t / 'c.js'], check=True)
    (t / 'page.js').write_text(page)
    subprocess.run(['node', '--check', t / 'page.js'], check=True)
open(sys.argv[2], 'w').write(s)
