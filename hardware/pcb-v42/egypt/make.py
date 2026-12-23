from pathlib import Path
import base64,csv,html
D=Path('../docs/references')
photos={key:D/(file+'.jpg') for key,file in zip(['S3','TFT','AMP','CHG','ENC'],['s3','display','amp','charger','encoder'])}
photos.update({'Case':Path('../case/exploded.png'),'PCB':Path('../cnc/copper-up.png')})
urls=dict(line.split() for line in open('sources.txt'))
urls['BAT']='https://learn.adafruit.com/li-ion-and-lipoly-batteries/protection-circuitry'
urls['R1']=urls['R2 / R3']=urls['R']
pages=[
('Small components','المقاومات والمكثفات','Seven line items · nine parts','1206 means 3.2 × 1.6 mm. If buying loose, get 5 of each resistor value and 2 each of C2 and Q1 as spares.','اطلب مقاس ١٢٠٦ للمقاومات والمكثف السيراميك. خُد كام قطعة زيادة عشان اللحام.'),
('Boards and audio','البوردات والصوت','Match the photographed variants','The five listing photos you supplied are included here and on page 3. Check actual pin rows, board sizes and shaft alignment against the 1:1 print.','طابق ترتيب البنات والمقاسات على الورقة المطبوعة بالحجم الطبيعي قبل ما تشتري.'),
('Power and wiring','الباور والتوصيلات','Check polarity and load ratings','Match the charging current to the cell datasheet. Check the switch and converter against the measured load. Test the converter at 5.0 V before connecting the electronics.','راجع قطبية الفيشة وتيار شحن البطارية. ما توصلش البوست واليو إس بي بتاع البوردة مع بعض.'),
('Board and enclosure','البوردة والعلبة','Mechanical parts for one unit','Dimensions are nominal. Dry-fit the modules on the blank and check the battery, wiring and knob travel before closing. Do not compress the cell.','جرّب التركيب قبل اللزق. اتأكد إن الزرار بيلف وبيتضغط بحرية وإن مفيش ضغط على البطارية.')]
rows='''R1|1|1 kΩ SMD resistor|مقاومة إس إم دي واحد كيلو أوم|1206 · ¼ W · 1% preferred · common code 102 or 1001|Q1 base resistor. Ask for 1K, not 1 ohm.
R2 / R3|2|100 Ω SMD resistors|مقاومتين إس إم دي مية أوم|1206 · ¼ W · 1% preferred · common code 101 or 1000|One for each white LED. Three-digit 100 means 10 Ω.
C1|1|470 µF solid polymer capacitor|مكثف سوليد بوليمر ٤٧٠ ميكرو ٦٫٣ فولت|6.3 V · radial, low ESR · Ø8 × 8 mm high · pitch 3.5 mm|Check the height and pin spacing. Polarized. Stripe to GND.
C2|1|100 nF ceramic capacitor|مكثف سيراميك إس إم دي ١٠٠ نانو|0.1 µF · 104 · 1206 X7R · 16 V minimum · ±10% preferred|25 V or 50 V also works if it fits. No polarity. Beside AMP.
C3|1|220 µF electrolytic capacitor|مكثف كيماوي ٢٢٠ ميكرو ١٠ فولت|10 V · radial · Ø6.3 × 11 mm maximum envelope|Across the camera supply. Stripe to GND, positive to 5 V.
Q1|1|MMBT3904 NPN transistor|ترانزستور إم إم بي تي ٣٩٠٤ إس إم دي|SOT-23 · three pins · 1 base, 2 emitter, 3 collector|Check the part number. A leaded TO-92 2N3904 will not fit.
L1 / L2|2|3 mm diffused white LEDs|ليد أبيض مطفي ٣ ملي برجلين|Through-hole · milky lens · choose Vf and current together|With 100 Ω at 5 V, Vf of 3.0 V gives about 20 mA. Check rating.
S3|1|ESP32-S3 N16R8|بوردة إي إس بي ٣٢ إس ٣ بمنفذين تايب سي|16 MB flash · 8 MB PSRAM · 44 pins · dual USB-C|28 × 63.5 mm · two 22-pin rows, 25.4 mm apart. Check 5 V input.
TFT|1|1.8 inch ST7735S SPI TFT|شاشة ألوان ١٫٨ بوصة إس بي آي ٨ بنات|128 × 160 · 34 × 58 mm · 8 display pins · 3.3 V compatible|Confirm backlight current limiting. Leave the four SD pins open.
MIC|1|INMP441 digital microphone|موديول مايك ديجيتال آي تو إس|3.3 V I²S · round Ø14 mm target · six terminals|VDD, GND, L/R, SCK, WS, SD. Wire L/R separately to its pad.
AMP|1|MAX98357A mono amplifier|موديول أمبليفاير صوت ديجيتال مونو|I²S · 18 × 19 mm · 7 pins · 3.3 V in this build|Check LRC, BCLK, DIN, GAIN, SD, GND, VIN. Omit screw block.
SPK|1|Mini round speaker|سماعة صغيرة ٨ أوم وات أو اتنين|8 Ω · 1–2 W · Ø28 mm · less than 5.5 mm deep|Use both amplifier outputs. Neither speaker wire goes to GND.
ENC|1|HW-040 / KY-040 rotary encoder|روتاري إنكودر ببوش بوتون|5 pins · 25 × 18 mm · 6 mm D shaft · push switch|Confirm 13 mm shaft-to-header offset. Fit straight pins if aligned.
CAM|1|AI Thinker ESP32-CAM|بوردة كاميرا إي إس بي ٣٢ بالكاميرا والفلاتة|OV2640 camera and ribbon included · board with PSRAM|Optional ESP32-CAM-MB programmer for flashing. No SD card.
CHG|1|TP4056 USB-C with protection|موديول شحن ليثيوم تايب سي بالحماية|1S · 4.2 V termination · 17.2 × 28 mm · four output pads|USB up, left to right OUT−, B−, B+, OUT+. Verify hole spacing.
BOOST|1|MT3608 adjustable boost converter|موديول رافع جهد متغير ببوتمتر|16.2 × 36 mm target · 1S input · set output to 5.0 V|Select the compact board. Confirm output under load and heat.
BAT|1|1S LiPo pouch cell|بطارية ليثيوم بوليمر فلات ألف مللي أمبير ساعة|3.7 V nominal · 4.2 V full · 1000 mAh · 30 × 48 × 6 mm|Check maximum charge and discharge current, plug and lead space.
SW|1|Latching push switch|مفتاح كبس تثبيت دوسة يفتح ودوسة يقفل|5.8 × 5.8 mm body · 6 pins · self-locking, push ON / OFF|Use COM and NO. Verify DC rating. A momentary switch will not work.
Pins|2 strips|Straight male pin headers|مسطرة بنات ذكر مستقيمة صف واحد|2.54 mm pitch · two 40-way breakaway strips if boards are bare|Cut 22 + 22 + 7 + 5 pins. Use 4 individual charger links.
Wire|1 set|Hook-up wire and battery plug|سلك شعر مرن ملون وفيشة بطارية مطابقة|~2 m of 28–30 AWG signal wire · mic insulation OD ≤0.85 mm|Add load-rated flexible power wires and the mating battery connector.
Fixing|1 set|Insulation and mounting tape|شريط كابتون وشرنك حراري ودبل فيس رفيع|Polyimide tape · small heat shrink · mounting tape ≤0.5 mm|Add nonconductive shims for spacing. Keep the mic port clear.
PCB|1|Remi 4.2C copper board|بوردة نحاس وش واحد فايبر|Single-sided FR4 · 1.6 mm thick · finished size 53 × 90 mm|For the sample CAM layout allow 73 × 110 mm stock plus fixture space.
Case|1 set|Printed enclosure and dial|علبة مطبوعة ثري دي بالبكرة والزرار|PETG · use the matching V4.2 3MF with all six printed groups|Shell, back, battery barrier, board spacers, knob and power button.
Cover|1|Front acrylic cover|وش أكريليك شفاف للشاشة|43 × 59 × 1.2 mm · rounded corners R6|Leave 28.6 × 35.6 mm clear for the active display.
Window|1|Clear camera window|شباك أكريليك شفاف للكاميرا|32 × 8.8 × 1.2 mm · clear, scratch-free acrylic|Check camera focus and LED reflections before bonding.
Mount|1|Adhesive magnetic ring|حلقة مغناطيس لزق للضهر|54 mm outside · 46 mm inside · 0.8 mm thick|For the magnetic mount. Check attraction to your stand first.
Screws|4|M2 × 8 mm screws|أربع مسامير إم اتنين طول ٨ ملي|2 mm thread diameter · length 8 mm · verify head clearance|Two board fixings and two lower back-cover screws.
Screw|1|M2 × 20 mm countersunk screw|مسمار إم اتنين غاطس طول ٢٠ ملي|2 mm thread diameter · length 20 mm · countersunk head|Upper back-cover fixing. Confirm engagement and tip clearance.'''.splitlines()
def icon(k):
 def path(d,col='#314455',w=3):return f'<path d="{d}" stroke="{col}" stroke-width="{w}" fill="none"/>'
 def rect(x,y,w,h,c,r=3):return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" rx="{r}"/>'
 def circ(x,y,r,c):return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}"/>'
 def tx(v,y,col='#fff',s=13):return f'<text x="60" y="{y}" font-size="{s}" font-weight="bold" text-anchor="middle" fill="{col}">{v}</text>'
 navy='#1f3442';sil='#adb8c4';g='#c49a56';t='#147b72'
 if k in ['R1','R2 / R3','C2']:
  a=rect(14,28,92,42,sil)+rect(29,28,62,42,'#c8a16c' if k=='C2' else '#283138',0)+path('M15 30H105','#eef2f3',2)+(tx('102' if k=='R1' else '101',55,s=21) if k!='C2' else '')+tx('1206',86,navy,12)
 elif k=='C1':a=path('M47 50V97M73 50V88',sil,4)+rect(29,17,62,55,'#a7bcc2',6)+rect(29,20,62,47,t,4)+rect(78,20,12,47,navy)+tx('470',41)+tx('6.3 V',56,s=11)+path('M81 40h6 M81 52h6','#fff',2)+f'<ellipse cx="60" cy="18" rx="31" ry="7" fill="#dce4e6"/>'
 elif k=='L1 / L2':
  a=''.join(path(f'M{x-6} 47V96M{x+6} 47V83',sil,3)+circ(x,32,16,'#dbe4eb')+rect(x-16,32,32,23,'#dbe4eb',0)+rect(x-19,54,38,6,'#b3c9d0')+path(f'M{x-10} 39V31q0 -7 7 -9','white',4) for x in [35,85])
 elif k=='SPK':a=''.join(circ(60,50,r,c) for r,c in [(44,sil),(40,navy),(35,'#525e66'),(26,'#38474d'),(13,navy)])+tx('8 Ω',54,s=10)
 elif k=='SW':a=''.join(rect(x,y,7,22,sil) for x in [33,57,80] for y in [12,68])+rect(21,25,78,51,navy)+rect(26,29,68,42,'#587c86')+rect(43,33,34,34,'#eee')+rect(47,34,26,26,'#fff')
 elif k=='BAT':a=path('M60 35Q60 2 104 10','#c43232')+path('M66 35Q66 7 104 16')+rect(20,20,80,67,'#e9b642')+rect(23,30,74,54,'#c9d6db')+tx('3.7 V',55,navy)+tx('1000 mAh',70,navy,10)
 elif k=='Pins':a=''.join(rect(x,16,5,68,g,0) for x in range(10,114,13))+rect(6,46,105,17,navy)
 elif k=='Wire':a=''.join(path(f'M10 {27+i*10}q20 -21 48 0t49 0',c,5) for i,c in enumerate(['#d84032',navy,g,t,'#5585af']))+rect(97,21,17,58,sil)
 elif k=='Fixing':a=circ(42,46,34,'#e7a337')+circ(42,46,21,'white')+circ(80,66,27,navy)+circ(80,66,18,'white')
 elif k in ['Cover','Window']:a=rect(29,6,62,88,navy,9)+rect(38,20,44,54,'#c1dfeb') if k=='Cover' else rect(8,34,104,32,'#a4cddd',4)+rect(12,37,96,25,'#d5edf6')
 elif k=='Mount':a=circ(60,50,45,sil)+circ(60,50,38,'white')
 else:
  h=48 if k=='Screws' else 74
  a=rect(52,17,16,h,sil)+''.join(path(f'M51 {i}l18 -4','#607381',2) for i in range(30,h+16,5))+(rect(42,13,36,14,navy) if h==48 else '<path d="M38 9H82L67 25H53Z" fill="#526676"/>')
 return f'<svg viewBox="0 0 120 100">{a}</svg>'
def pic(k):
 p=photos.get(k,Path(k+'.jpg'))
 if not p.exists():return icon(k)
 return '<img src="data:image/'+('png' if p.suffix=='.png' else 'jpeg')+';base64,'+base64.b64encode(p.read_bytes()).decode()+'">'
doc='''<!doctype html><html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>Remi 4.2C • Egyptian parts guide</title><style>
@page{size:A4;margin:0}*{box-sizing:border-box}body{margin:0;background:#e7eeed;color:#153448;font-family:Arial,sans-serif}section{width:210mm;height:297mm;background:white;padding:12mm 13mm;margin:6mm auto;break-after:page}section:last-child{break-after:auto}.pair,header{display:flex;align-items:center;justify-content:space-between;gap:2mm}header{font-weight:700;color:#007865;letter-spacing:1.4px;font-size:9pt}h1{font-size:21pt;margin:4mm 0 2mm}h2{font-size:17pt;margin:2mm 0}small{color:#536971;font-size:9pt}main{margin-top:4mm;border-top:1.5pt solid #153448}article{height:28.4mm;border-bottom:1px solid #cedcd9;display:grid;grid-template-columns:28mm 1fr 17mm;gap:3mm;align-items:center}img,svg{width:100%;height:24mm;object-fit:contain}strong{font-size:11.3pt}b[dir]{font-size:11.5pt;color:#007461}p{margin:1.1mm 0 0;font-size:9.4pt;line-height:1.19}p+p{color:#465f6d;font-size:8.9pt}aside{text-align:center;font-size:8.5pt;font-weight:bold;line-height:1.6}aside span{display:block;color:#007461;font-size:10pt}a{color:#146e83;font-size:8.2pt}footer{background:#edf6f3;padding:2.8mm 3.3mm;margin:4mm 0 2mm;border-left:3px solid #09806d}footer p[dir]{font-size:11pt;color:#153448}input{width:13px;height:13px;vertical-align:middle;margin:0 1mm 0 0}.end{font-size:8.25pt;color:#486270}article:has(input:checked){background:#ebf6ec}
@media print{body{background:white;-webkit-print-color-adjust:exact}section{margin:0}input{appearance:none;border:1px solid #698189;border-radius:2px}input:checked{background:#007461}}
@media screen and (max-width:780px){section{width:100%;height:auto;padding:16px;margin:10px auto}article{height:auto;min-height:110px;grid-template-columns:18% 1fr 14%;gap:7px;padding:10px 0}.pair{display:block}b[dir]{display:block;text-align:right}h2{margin:0 0 8px}header{font-size:8pt}strong{font-size:11pt}}
</style>'''
with open('Remi-EG.csv','w',encoding='utf-8-sig',newline='') as f:
 w=csv.writer(f);w.writerow(['Reference','Quantity','English','Egyptian Arabic','Specification','Fit / notes','Reference URL'])
 for i,(title,ar,sub,note,arnote) in enumerate(pages):
  doc+=f'<section><header>REMI &nbsp; / &nbsp; 4.2C &nbsp; • &nbsp; EGYPT <span>0{i+1} &nbsp; / &nbsp; 04</span></header><div class="pair"><h1>{title}</h1><h2 dir="rtl">{ar}</h2></div><small>{sub} &nbsp; • &nbsp; Quantities for one device</small><main>'
  for row in rows[i*7:i*7+7]:
   k,q,en,arab,spec,fit=row.split('|')
   url=urls.get(k,''); w.writerow(row.split('|')+[url])
   name=next((v for s,v in [('ram-e','RAM'),('uge-one','UGE'),('makers','Makers'),('fut-','Future'),('ekostra','Ekostra'),('adafruit','Safety')] if s in url),'')
   link=f'<a href="{url}">{name}</a>' if url else ''
   doc+=f'<article>{pic(k)}<div><div class="pair"><strong>{en}</strong><b dir="rtl">{arab}</b></div><p>{spec}</p><p>{fit}</p></div><aside>{k}<span><input type="checkbox">{q}</span>{link}</aside></article>'
  credit=['Makers photos for C3 and Q1. Other images are illustrations. Codes vary by manufacturer.','Your module photos, Future Electronics Egypt microphone and RAM camera. Speaker illustrated.','Your charger photo and RAM converter photo. Other parts illustrated. Links are examples, verify fit.','Project board and enclosure previews. Other items illustrated. All dimensions are in millimetres.'][i]
  doc+=f'</main><footer><p>{note}</p><p dir="rtl">{arnote}</p></footer><div class="end">{credit}</div></section>'
Path('Remi-EG.html').write_text(doc+'</html>')
