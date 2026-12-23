# /// script
# requires-python = ">=3.11"
# dependencies = ["shapely>=2","matplotlib","reportlab"]
# ///
"""Generate assembly booklet and rebuild the matching carrier."""
from build_board import *
import csv
c = Canvas(str(HERE/"remi-v4.2-assembly.pdf"), pagesize=(210*mm,297*mm), invariant=True)
c.setTitle("Remi 4.2 | Soldering, harness and parts")
for font, suffix in [("Body",""), ("Head","-SemiBold")]:
    pdfmetrics.registerFont(TTFont(font, str(FONT.with_name("DMSans"+suffix+".ttf"))))
ink, accent, mute = "#142F3F", "#007767", "#486573"
def label(x,y,s,size=10,color=ink,bold=False):
    c.setFillColor(HexColor(color))
    c.setFont("Head" if bold else "Body",size)
    c.drawString(x*mm,y*mm,s)
def line(x,y,x2,y2,col="#B9CCCE",w=.2):
    c.setStrokeColor(HexColor(col))
    c.setLineWidth(w*mm)
    c.line(x*mm,y*mm,x2*mm,y2*mm)
def draw(g,x,y,scale=1,mirrored=False,color="#000000"):
    c.saveState()
    c.translate((x+W*scale if mirrored else x)*mm,y*mm)
    c.scale((-1 if mirrored else 1)*mm*scale,mm*scale)
    c.setFillColor(HexColor(color))
    for q in polys(g):
        p = c.beginPath()
        for r in [q.exterior,*q.interiors]:
            p.moveTo(*r.coords[0])
            for pt in list(r.coords)[1:]: p.lineTo(*pt)
            p.close()
        c.drawPath(p,stroke=0,fill=1,fillMode=0)
    c.restoreState()
red='#BA4032'; gold='#FDBE52';violet='#734B9C';blue='#1A70A4'
def page(i,title,sub):
    label(14,281,'REMI     /     REV 4.2      •      WORKSHOP',9,accent,True)
    label(175,281,'0%d    /    06'%i,9,mute,True)
    label(14,266,title,23,ink,True)
    label(14,258,sub,10,mute)
    line(14,253,196,253)
    line(14,16,196,16)
    label(14,10,'PROTOTYPE     /     Match the physical parts before fabrication. Use the separate 1:1 sheet for fit.',8.7,mute)
def txt(x,y,s,w=181,size=10,col=ink,b=False):
    size=min(size,w*mm*size/pdfmetrics.stringWidth(s,'Head' if b else 'Body',size))
    if size<7.2: print('small',size,s)
    label(x,y,s,size,col,b)
def notes(x,y,t,ls,w=79):
    txt(x,y,t,w,11,accent,True)
    for k,s in enumerate(ls.split('|')):txt(x,y-6-k*5,s,w,9.6)
page(1,'Placement and soldering','USB edge up on both views. Flip the board left to right. All solder joints on the carrier go on the rear.')
for rev,x,title in [(False,14,'01    COMPONENT FACE'),(True,110,'02    SOLDER FACE')]:
    label(x,245,title,10,accent,True)
    def plot(g,col):draw(g,x,94,1.6,rev,col)
    plot(BOARD,ink)
    if rev:plot(allcu,'#24546A')
    for n,net,u,v,a,b,d in pads:
        part=n.split('.')[0]
        if part in ('CAM','LT','BOOST','IN'):plot(Point(u,v).buffer(0.84),'#FF8066')
        elif rev:plot(oval(u,v,a,b),gold)
    plot(back if rev else front,'#FFFFFF')
    plot(allholes,'#FFFFFF')
notes(14,85,'01    Rear surface parts first','R1 = 1 kΩ. R2 and R3 = 100 Ω each.|Q1 upper left E (2), upper right B (1), lower C (3).|C2 = 100 nF, either way. Keep parts below 1.7 mm.|Leave the three round test points open.',86)
notes(110,85,'02    Prewire the 15 coral holes','CAM × 6 and LIGHT × 4 sit under the S3.|BOOST × 2 and IN × 3 sit under the charger.|Feed from rear. Clip front ends to ≤0.2 mm and|insulate. Keep wire runs away from other lands.',86)
notes(14,52,'03    Front modules','Fit amp, encoder and charger with temporary shims.|Fit C1 stripe upper left and + lower right as seen|from the front. Connect TFT and mic before closing.|Seat the S3 last. Clear the antenna cutout.',86)
notes(110,52,'04    Inspect before closing','Trim rear pin tails to ≤1.4 mm beyond the PCB.|Check the four unsoldered holes on page 2.|Use the barrier slots for rear wires. Keep the cell|clear of screws, solder, cut ends and cable pressure.',86)
c.showPage()
page(2,'Every controller pin','Component face with USB up. Position 01 is nearest USB on each row. Numbers count positions on this sheet.')
for x,head,seq,usage in [(14,'LEFT   /   J3',LEFT,{0:'Ground',1:'Ground',15:'CAM IO15 • select',16:'CAM IO14 • clock',17:'CAM IO2 • data',18:'CAM U0R • command',21:'Ground'}),(108,'RIGHT   /   J1',GPIO,dict(enumerate(['Ground','Boost and CAM supply','Bare hole','TFT SCK','TFT SDA / MOSI','TFT A0 / DC','TFT RESET','TFT CS','Bare hole','Bare hole','Encoder SW','Encoder DT','Encoder CLK','Amp DIN','Amp BCLK','Amp LRC','Mic SD','Mic WS','Mic SCK','Bare hole','Display supply','Audio and encoder supply'])))]:
    label(x,242,head,12,accent,True)
    for j,s in enumerate(seq):
        y=231-8.25*j
        line(x,y-2.5,x+87,y-2.5)
        val=usage.get(j,'Isolated pad')
        label(x,y,'%02d'%(j+1),9,mute)
        label(x+11,y,('IO' if isinstance(s,int) else '')+str(s),10,ink,True)
        txt(x+31,y,val,56,9.6,red if val=='Bare hole' else mute if val=='Isolated pad' else accent)
notes(14,46,'Four bare holes • leave unsoldered','GPIO14, GPIO46, GPIO3 and RST pass through holes without copper. Trim and insulate their tails.|The 15 isolated J3 pads can hold header pins. Keep them separate. Solder all four grounds and both 3V3 pins.|The two 3V3 branches only join through the S3. Check continuity after fitting it. Leave reserved pins alone.',181)
c.showPage()
page(3,'Display and microphone','Wire the screen by name. The order changes between the two boards. Crossings in this diagram are insulated.')
label(14,242,'CARRIER   /   TOP TO BOTTOM',10,accent,True)
label(126,242,'TFT   /   LEFT TO RIGHT',10,accent,True)
src=['GND','LED','VCC','SCK','SDA','A0','RST','CS']
dst=['LED','SCK','SDA','A0','RST','CS','GND','VCC']
cols=[ink,'#C27910',red,blue,accent,violet,'#A84470','#547830']
def wire(x,y,u,v,col):
    for color,width in [('#ffffff',2.1),(col,.74)]:
        c.setStrokeColor(HexColor(color));c.setLineWidth(width*mm)
        c.bezier(x*mm,y*mm,(x+26)*mm,y*mm,(u-26)*mm,v*mm,u*mm,v*mm)
    for a,b in [(x,y),(u,v)]:
        c.setFillColor(HexColor(col));c.circle(a*mm,b*mm,1.25*mm,fill=1,stroke=0)
for j,s in enumerate(src):
    y=231-j*10; k=dst.index(s);v=231-k*10
    label(14,y-1,'%d    %s'%(j+1,s),10,cols[j],True)
    label(40,y-1,['GND','3V3','3V3','IO13','IO12','IO11','IO10','IO9'][j],9,mute)
    wire(58,y,134,v,cols[j])
    label(141,v-1,'%d    %s'%(k+1,'RESET' if s=='RST' else s),10,cols[j],True)
notes(14,149,'Look at the lit face with the eight holes at the top','This matches the supplied red V1.1 display rotated for installation. Leave its four SD pins open.|Use flexible leads with no rigid header. Route flat above the panel, then down beside the S3. Insulate tails|over USB and keep them ≤0.35 mm. Confirm the LED input has current limiting for 3.3 V before power.',181)
line(14,124,196,124)
label(14,115,'INMP441    /    SIX INDIVIDUAL LEADS',12,accent,True)
for j,(s,t,z) in enumerate(zip(['3V3','GND','L/R','SCK','WS','SD'],['VDD','GND','L/R','SCK','WS','SD'],['3.3 V','Ground','Left channel • grounded on PCB','GPIO4 • clock','GPIO5 • word select','GPIO6 • audio into S3'])):
    y=104-j*9
    label(14,y-1,f'{j+1}    {s}',10,ink,True)
    wire(42,y,99,y,[red,ink,violet,blue,accent,'#527830'][j])
    label(105,y-1,t,10,ink,True);label(126,y-1,z,9.5,mute)
notes(14,46,'Carrier order runs left to right on the component face','The module itself has two rows. Match labels and use all six wires. L/R and GND share copper on the carrier.|Use wire up to 0.85 mm OD. Bend toward the dial, then left above the encoder. Keep the sound port clear.|Check the L/R wire to ground and isolation from 3V3. The nominal pad edge clears the encoder by 5.60 mm.',181)
c.showPage()
def mapping(x,y,title,rows,col=accent):
    txt(x,y,title,85,11,col,True)
    for j,row in enumerate(rows.split('|')):
        a,b=row.split('>')
        h=y-9-j*7.6
        txt(x,h,a,24,9.4,ink,True)
        line(x+25,h+1,x+35,h+1,col,.5)
        for xx in [25,35]:
            c.setFillColor(HexColor(col));c.circle((x+xx)*mm,(h+1)*mm,.85*mm,fill=1,stroke=0)
        txt(x+38,h,b,47,9.4)
page(4,'Audio, controls and camera','Read the amplifier and encoder rows from top to bottom on the front. Keep the USB edge at the top.')
mapping(14,241,'MAX98357A    /    HEADER ON LEFT','LRC>GPIO7|BCLK>GPIO15|DIN>GPIO16|GAIN>Isolated • default gain|SD>Isolated • module bias|GND>Ground|VIN>3V3',violet)
mapping(109,241,'HW-040    /    HEADER ON RIGHT','CLK>GPIO17|DT>GPIO18|SW>GPIO8|+>3V3|GND>Ground',blue)
mapping(109,190,'SPEAKER    /    DIRECT TO AMP','OUT−>Speaker −|OUT+>Speaker +',violet)
notes(14,159,'Before seating these boards','Leave off the amp screw terminal. Solder the speaker pair directly by polarity. Neither lead goes to GND.|Confirm the module enables SD by default. Set the underside at 2.2 mm above the PCB. Keep wiring low.|Replace the encoder’s right-angle header with straight pins only if shaft and holes align. Use 1.6 mm shims.|Check shaft alignment at the shell before soldering. The assumed centre-to-header distance is 13 mm.',181)
line(14,128,196,128)
mapping(14,119,'CAM    /    REAR ROW, LEFT TO RIGHT','5V>Camera 5V|15>IO15 • S3 GPIO41|GND>Camera GND|14>IO14 • S3 GPIO42|2>IO2 • S3 GPIO2|U0R>RX0 • S3 GPIO1',blue)
mapping(109,119,'LIGHT    /    REAR LEFT TO RIGHT','L1>LED 1 anode via R3|L2>LED 2 anode via R2|L−>Both cathodes via splice|13>Camera IO13 to R1',accent)
notes(109,74,'LED driver','5V feeds each 100 Ω resistor. Q1 sinks L−.|R1 feeds the base. Emitter goes to ground.|Insulate the common cathode splice.',86)
notes(14,45,'Six camera leads plus one light-control lead','Fit C3 directly at the camera, positive to 5V and stripe to GND. Keep the harness under 100 mm, GND by IO14.|Program the disconnected camera first. No SD card. Leave U0T, IO0, IO4, IO12, IO16, 3V3 and VCC unused.|Use a true GND pin. The other ground positions need no extra leads. Seat the OV2640 flex with power off.',181)
c.showPage()
page(5,'Power and first test','Keep the battery unplugged. Read the charger from the component side with its USB-C connector up.')
label(14,242,'TP4056    /    PROTECTED OUTPUTS',11,accent,True)
for i,(k,t,d,col) in enumerate([('OUT−','GND','Protected return',ink),('B−','BAT−','Cell negative',blue),('B+','BAT+','Cell positive',red),('OUT+','SW1','Switch common',violet)]):
    x=15+i*46
    txt(x,231,k,39,12,col,True)
    line(x+4,227,x+4,216,col,.8)
    txt(x,210,t,39,11,col,True);txt(x,203,d,42,9)
notes(14,191,'Check the outer terminals first','Charger hole centres from the leftmost hole are 0, 2.54, 11.46 and 14 mm per the drawing. The product photo|suggests different spacing. Overlay the module on the 1:1 sheet. Use individual insulated links if needed.|Carry OUT− to CHG GND. The PWR GND hole is spare. Never bridge B− to GND. Leave USB input pads unused.',181)
mapping(14,159,'SWITCH AND BOOST INPUT','SW1>Switch COM|SW2>Switch NO|IN+>MT3608 VIN+|IN−>MT3608 VIN−')
mapping(109,159,'BOOST OUTPUT AND CELL','BOOST 5V>MT3608 VOUT+|BOOST GND>MT3608 VOUT−|BAT+>Cell plug +|BAT−>Cell plug −',red)
notes(14,116,'Identify switch terminals with a meter','Use one latching pole. Leave NC and the second pole open. SW2 joins IN+ on the carrier. Fit insulated leads.|Check the switch, wire, converter and charger ratings against measured peak load and the cell specifications.',181)
line(14,98,196,98)
for j,(t,s) in enumerate([
('01    Cold checks','Battery, boost and USB disconnected. Check for rail shorts, polarity and stray solder.'),
('02    Bench supply','Confirm the exact S3 accepts 5 V input at the header. Test with current limiting and USB out.'),
('03    Trim boost','With its output isolated from the PCB, set 5.0 V. Check polarity and regulation under load.'),
('04    Test rails','Use the rear 3V3, 5V and GND lands. Check Wi-Fi, capture, both LEDs, sound, mic and click.'),
('05    USB isolation','Disconnect boost output before USB programming. USB alone may leave CAM unpowered.'),
('06    Cell last','Confirm polarity and allowed charge current. Switch off for charging. Avoid pouch pressure.')]):
    y=89-j*11
    txt(14,y,t,36,9.5,accent,True);txt(52,y,s,144,9.35)
txt(14,22,'Stop if polarity, rail voltage or temperature is unexpected. Do not bridge the S3 USB supply pads by guesswork.',181,9.3,red,True)
c.showPage()
page(6,'Components and hardware','Quantities for one device. Dimensions are in millimetres. Confirm variant, height and current ratings before buying.')
with open(HERE/'components.csv') as f:
    for j,row in enumerate(csv.reader(f)):
        y=243-j*7.23
        assert len(row)==4,row
        line(14,y-2.3,196,y-2.3)
        for i,(x,w,s) in enumerate(zip([14,34,47,109],[19,12,60,87],row)):
            txt(x,y,s,w,9.2,accent if i==0 or not j else ink,i==0 or not j)
txt(14,29,'Tools    •    Multimeter, current-limited bench supply, soldering iron, flux, flush cutters, calipers and temporary shims.',181,9,mute)
txt(14,22,'Use the matching V4.2 front shell and knob. Verify fit on paper and a physical blank before ordering copper.',181,9.3,red,True)
c.save()
