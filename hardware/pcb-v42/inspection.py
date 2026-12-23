"""Vector shop drawings, in the same millimetre coordinates as the Gerbers."""
from reportlab.pdfgen.canvas import Canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.units import mm
from reportlab.lib.colors import HexColor

def inspection():
    c = Canvas(str(HERE/"print-1to1.pdf"), pagesize=(210*mm,297*mm), invariant=True)
    c.setTitle("Remi 4.2 | Assembly and copper inspection")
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
    def page(num,title,subtitle):
        label(15,281,"REMI    /    ELECTRONICS                                     REV  4.2",9,accent,True)
        label(175,281,f"0{num}   /   03",9,mute,True)
        line(15,277,195,277,accent,.45)
        label(15,263,title,24,ink,True)
        label(15,255,subtitle,10,mute)
        line(15,17,195,17)
        label(15,10,"53 × 90 mm     /     FR4   1.6 mm     /     Single copper face     /     Prototype",9,mute)
    page(1,"Check the fit before ordering","Print this A4 page at 100% with scaling off. Check the reference bar before placing modules.")
    label(15,241,"01    MODULE SIDE",10,accent,True)
    label(111,241,"02    TRANSFER ARTWORK",10,accent,True)
    label(15,235,"USB connectors at the top",9,mute)
    label(111,235,"Toner against the copper. Print as shown.",9,mute)
    draw(BOARD.boundary.buffer(.1).union(front).union(allholes),30,136)
    draw(allcu.difference(allholes),126,136)
    for x in (126,179):
        for y in (136,226):
            dx,dy = (-1 if x==126 else 1),(-1 if y==136 else 1)
            line(x+dx,y,x+4*dx,y,"#000000")
            line(x,y+dy,x,y+4*dy,"#000000")
    line(15,119,115,119,ink,.35)
    for j in range(11):
        h=2 if j in (0,10) else 1
        line(15+10*j,119-h,15+10*j,119+h,ink,.35)
    label(121,117.7,"100 mm between end marks",10,ink,True)
    label(15,102,"Mechanical checks",16,ink,True)
    for i,(a,b) in enumerate([
        ("Controller","22 pins per side, 2.54 mm pitch, 25.4 mm between rows. Check both USB openings."),
        ("Charger","Confirm the four terminals follow the printed order. Check the actual socket height."),
        ("Antenna","Route the 18.3 × 6.7 mm opening with 1.2 mm corner radii. Use the profile file."),
        ("Fasteners","Align all three mounting holes with the posts before soldering the modules."),
        ("Battery barrier","Pass the wires through their slots. Check that solder tips stay clear of the cell.")]):
        y=90-11*i
        line(15,y+6,195,y+6)
        label(15,y,a,9.5,accent,True)
        label(53,y,b,9.2)
    label(15,29,"For fabrication, use the Gerber profile and drill file. The transfer image contains copper only.",9.4,mute)
    c.showPage()
    page(2,"Trace the connections","View from the solder side, USB at the top. The drawing is enlarged 2×. Colours identify copper groups.")
    palette=[("Supply  5 V","#B83738",["5V"]),("Supply  3.3 V","#BD6200",["3V3"]),
             ("Camera link","#006CA1",["CCS","CCLK","CDAT","CCMD"]),("Audio","#764598",["DIN","LRC","BCLK","MSD","MWS","MSCK"]),
             ("Screen and knob","#007560",["SCK","SDA","A0","RST","CS","SW","DT","CLK"]),
             ("Ground","#B6CBD1",["GND"]),("Other copper",ink,[])]
    draw(BOARD.boundary.buffer(.075),15,63,2,True,ink)
    for net,g in copper.items():
        colour=next((c0 for _,c0,keys in palette if net in keys),ink)
        draw(g.difference(allholes),15,63,2,True,colour)
    for net,x,y in probes:
        draw(Point(x,y).buffer(1).difference(Point(x,y).buffer(.72)),15,63,2,True,ink)
        label(82,63+2*y-1,net,8,ink,True)
    for i,(title,col,_) in enumerate(palette):
        y=238-i*6.8
        line(130,y+1,137,y+1,col,1.7)
        label(140,y,title,9.5)
    def block(y,title,rows):
        line(130,y+6,195,y+6)
        label(130,y,title,11,accent,True)
        for i,row in enumerate(rows): label(130,y-7-5.25*i,row,9.2)
    block(184,"Camera row",["From left to right on this view","5V   /   15   /   GND   /   14   /   2   /   U0R","Wire the separate 13 pad to IO13.","Keep GND beside the clock, IO14."])
    block(146,"Probe points",["Top to bottom on the three round","lands near the centre of the board","3V3   /   5V   /   GND","Test before installing the barrier."])
    block(108,"Copper rules",["0.45 mm routed tracks","0.81 mm closest track pair","0.30 mm closest copper features","0.60 mm to a routed edge","98 unplated holes"])
    label(15,49,"Before power",15,ink,True)
    label(15,41,"Confirm each rail is isolated from ground. The two 3.3 V branches join through the S3 module.",10)
    label(15,34,"Check BAT− stays separate from board ground. Disconnect the boost output before USB programming.",10)
    label(15,27,"Use a current-limited supply for the first test. Measure both rails during a camera capture with audio.",10)
    c.showPage()
    page(3,"Microphone and encoder fit","Component side, USB at the top. Both details are drawn at 3× scale. Dimensions are in millimetres.")
    # Show the old obstruction and new exposed row at matching scale.
    for old,ox in [(True,15),(False,111)]:
        oy=133
        label(ox,241,"V3    /    BLOCKED" if old else "V4.2    /    SIX LEADS",10,"#B2352A" if old else accent,True)
        def detail(g,col):
            draw(g.intersection(box(24,1,52,34)),ox-72,oy,3,False,col)
        detail(box(24,1,52,34),"#EEF3F4")
        detail(box(24,26.4,28.8,34),"#B6CBD1")
        y0=14 if old else KY
        capx,capy=(44.25,28) if old else C1
        detail(Point(capx,capy).buffer(4),"#8BA4AE")
        label(ox+(capx-24)*3-2.2,oy+capy*3-1,"C1",9,ink,True)
        detail(box(17,y0-9.5,45.4,y0+9.5) if old else box(17.5,3.5,42.5,21.5),ink)
        detail(Point(26.5,y0).buffer(3.5),"#536E7F")
        label(ox+18,oy+y0*3-1.3,"KY-040",11,"#ffffff",True)
        for k in range(5):
            detail(Point(44.1 if old else EX,y0+P*(2-k)).buffer(.58),"#E7BB70")
        labels={"LR":"L/R","MSD":"SD","MWS":"WS","MSCK":"SCK","GND":"GND","3V3":"3V3"}
        for k,(net,xx) in enumerate((n,v) for n,v in mic_x.items() if not old or n!="LR"):
            px,py=(35.2,22.24+P*k) if old else (xx,MIC_Y)
            blocked=old and k==0
            colour="#CD4536" if blocked else accent
            detail(Point(px,py).buffer(.9),colour)
            detail(Point(px,py).buffer(.5),"#ffffff")
            tx,ty=ox+(px-24)*3,oy+py*3
            name=labels[net]
            if old:
                label(tx-12,ty-1,name,8,"#ffffff" if blocked else ink,True)
            else:
                label(tx-pdfmetrics.stringWidth(name,"Head",7)/mm/2,ty+4,name,7,ink,True)
        if not old:
            line(ox+37.95,oy+64.5,ox+37.95,oy+81.3,accent,.35)
            for yy in (64.5,81.3): line(ox+36.45,oy+yy,ox+39.45,oy+yy,accent,.35)
            label(ox+40,oy+72,"5.60",9,accent,True)
        label(ox,128,"3V3 hole under the encoder board" if old else "All six holes accessible from above",10,ink,True)
        label(ox,121,"The hole centre sat 1.26 mm inside its outline." if old else "The nearest pad edge clears the board by 5.60 mm.",8.9,mute)
    line(15,112,195,112)
    label(15,101,"Fit and wire the controls",16,ink,True)
    for i,(title,desc) in enumerate([
        ("01   Encoder","Use 1.6 mm temporary spacers to hold the boards parallel. Trim underside joints to 1.2 mm or less."),
        ("02   Capacitor","Fit C1 with its negative lead at the upper left. Check that the can clears the encoder and display."),
        ("03   Microphone","Wire left to right in the order 3V3, GND, L/R, SCK, WS, SD. Use six wires on 2 mm pitch."),
        ("04   Cable path","Turn the wires toward the knob, then left through the space above the encoder. Avoid the antenna."),
        ("05   Dial","Dry-fit before cutting the shaft. Check rotation and the full click stroke before attaching the back.")]):
        y=89-11*i
        label(15,y,title,9,accent,True)
        label(51,y,desc,8.55)
    label(15,26,"Use the V4.2 front shell. Check the 13 mm shaft-to-header offset and the charger pitch on your parts.",9.4,mute)
    c.save()
inspection()
