# /// script
# dependencies = ["markdown==3.11.4"]
# ///
"""Render the handbook from the repository Markdown. Run with uv run docs/manual.py."""
from pathlib import Path
import markdown,os,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
pages=(root/'IMPLEMENTATION.md').read_text().split('\n---\n')
css="""@page{size:A4;margin:0}*{box-sizing:border-box}
@font-face{font-family:DM;src:url(../../mobile-app/assets/fonts/DMSans.ttf)}
@font-face{font-family:DM;src:url(../../mobile-app/assets/fonts/DMSans-SemiBold.ttf);font-weight:bold}
body{margin:0;color:#163647;font:10.35pt/1.35 DM,Arial,sans-serif;print-color-adjust:exact;-webkit-print-color-adjust:exact}
article{position:relative;width:210mm;height:297mm;padding:13mm 15mm 16mm;break-after:page}
article:last-child{break-after:auto}header,footer{display:flex;justify-content:space-between;font:bold 9pt DM,sans-serif;letter-spacing:.6pt;color:#007663}
footer{position:absolute;bottom:9mm;width:180mm;border-top:1px solid #cbdcda;padding-top:2mm;font-size:8pt;color:#53717a}
h1{font-size:23pt;letter-spacing:-.5pt;line-height:1.12;margin:6mm 0 4mm}h2{font-size:13pt;margin:5mm 0 2mm;color:#007663}
p{margin:2.5mm 0}a{color:#006d76;text-underline-offset:2px}img{width:100%;object-fit:contain;height:89mm;display:block}
article:nth-child(1) img{height:86mm}article:nth-child(3) img{height:104mm}
table{border-collapse:collapse;width:100%;font-size:9.6pt}td,th{padding:1.7mm 2mm;text-align:left;border-bottom:1px solid #cfdfdc;vertical-align:top}td:first-child{width:27%;font-weight:bold}th{background:#17394a;color:white}tr:nth-child(even){background:#f3f7f7}
blockquote{margin:4mm 0 0;padding:1mm 4mm;background:#fff4dc;border-left:3px solid #d39328;font-size:9.8pt}
.split{display:grid;grid-template-columns:80mm 1fr;gap:7mm}.split img{height:136mm}.split h2:first-child{margin-top:0}.split{margin-bottom:4mm;font-size:10pt}
.pair,.photos{display:flex;gap:3mm;align-items:center}.pair img{width:49%;height:57mm}.photos img{width:18.4%;height:33mm}ol{padding-left:6mm}li{padding-left:2mm;margin:2.8mm 0}li::marker{font-weight:bold;color:#007663}
pre{background:#eef4f4;font-size:8pt;padding:3mm;line-height:1.65}code{font-family:Menlo,monospace;font-size:.9em}"""
body='<meta charset="utf-8"><title>Remi | Hardware implementation 4.2 and 4.2C</title><style>'+css+'</style>'
for i,p in enumerate(pages,1):
 html=markdown.markdown(p,extensions=['tables','fenced_code'])
 body+=f'<article><header><span>REMI &nbsp; / &nbsp; HARDWARE</span><span>DESIGN REVIEW &nbsp; • &nbsp; 4.2 + 4.2C</span></header>{html}<footer><span>PROTOTYPE &nbsp; / &nbsp; PHYSICAL VERIFICATION PENDING</span><span>{i:02} &nbsp; / &nbsp; {len(pages):02}</span></footer></article>'
# Keep relative links in Markdown. Avoid local filesystem addresses in PDF annotations.
import re
body=re.sub(r'<a href="(?!https?://)[^"]+">([^<]*)</a>',r'<strong>\1</strong>',body)
with tempfile.TemporaryDirectory() as tmp, tempfile.NamedTemporaryFile(suffix='.html',dir=root) as f:
 f.write(body.encode());f.flush()
 subprocess.run([os.getenv('CHROME','/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'),'--headless','--disable-gpu','--user-data-dir='+tmp,'--no-pdf-header-footer','--print-to-pdf='+str(root/'Remi-hardware.pdf'),Path(f.name).as_uri()],check=True)
