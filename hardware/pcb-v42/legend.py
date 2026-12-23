"""Assembly legends in board coordinates. Executed by build_board.py."""

def assembly_legends():
    front, back = [], []
    xy = {n: (x, y) for n, _, x, y, *_ in pads}

    def mark(side, s, x, y, size=1., anchor="c", turn=0):
        g = text(s, x, y, size, anchor, side is back)
        if turn:
            g = affinity.rotate(g, turn, (x, y))
        side.append(g)

    def corners(x0, y0, x1, y1, length=3.2):
        # Keep the middle of each edge free for cable labels.
        for x in (x0, x1):
            for y in (y0, y1):
                span = 1.4 if x0 == .75 and y > 89 else 1.9 if y == 61.9 else length
                r = 5.2 if y > 89 else 1.
                edge = frame(x0, y0, x1, y1, r, .2)
                front.append(edge.intersection(box(x-length, y-span, x+length, y+span)))

    def usb(x):
        front.append(Polygon([(x-3.2, 86.7), (x-1.4, 86.7), (x-2.3, 88.2)]))
        mark(front, "USB", x+.9, 87.4, 1.2)

    # Module alignment, looking down on the parts side.
    corners(.75, 26.4, 28.85, 89.2)
    corners(33.9, 61.9, 51., 89.2)
    corners(MX-2.54, AMP-16.51, MX+16.51, AMP+1.27)
    corners(KX-9, KY-9, EX+3.0, KY+9.)
    usb(14.8)
    usb(CX)
    front.append(art("mascot.png", 15.8, 14.8, 58.5).buffer(.035))
    mark(front, "ESP32-S3", 14.8, 46.9, 1.6)
    mark(front, "25.4 mm", 14.8, 44.2, 1.)
    mark(front, "ANTENNA", 9.5, 23., 1.)
    mark(front, "TP4056", 46., 81., 1.2)
    mark(front, "AMP", 46., 43.3, 1.4)
    mark(back, "C2", 40.1, 36.71, 1.)
    for side in (front, back):
        mark(side, "MIC", 26.4, 24.65, 1.05)
        side.append(box(29.7,25.71,41.56,25.89))
    mark(front, "KY-040", KX, KY+7.25, 1.2)
    front.append(Point(KX, KY).buffer(3.5).exterior.buffer(.1))
    front.append(Point(*C1).buffer(4.1).exterior.buffer(.1))
    mark(front, "470 µF", 46.35, 28.6, 1.)
    mark(front, "C1", 44.5, 26.8, 1.)
    for side in (front, back):
        mark(side, "+", 49.05, 27.15, 1.4)
        mark(side, "–", 43.65, 30, 1.3)

    # Keep the revision visible below the controller after assembly.
    front.append(art("wordmark.png", 12.7, 8.45, 15.65))
    mark(front, "REV 4.2", 8.45, 11.25, 1.2)
    back.append(art("wordmark.png", 19., 23.5, 13.5, True))
    mark(back, "BATTERY SIDE   /   REV 4.2", 23.5, 7., 1.05)

    aliases = {"LR": "L/R", "MSD": "SD", "MWS": "WS", "MSCK": "SCK"}
    power = {"OUT+": "SW1", "BAT+": "BAT+", "BAT-": "BAT–", "GND": "GND"}
    camera = {"CCMD": "U0R", "CDAT": "2", "CCLK": "14", "CCS": "15", "GND": "GND", "5V": "5V"}
    for n, (x, y) in xy.items():
        part, pin = n.split(".", 1)
        if part == "MIC":
            for side in (front, back):
                mark(side, aliases.get(pin,pin), x, y+2.85, 1.05, "c", 90)
        elif part in ("TFT", "AMP"):
            label = aliases.get(pin, pin)
            if pin == "3V3":
                label = {"TFT": "VCC", "AMP": "VIN", "MIC": "3V3"}[part]
            if part == "AMP":
                mark(front, label, x+1.65, y, 1., "l")
            else:
                # Each caption goes immediately above its own hole, clear of both modules.
                mark(front, label, x, y+1.27, .80)
        elif part == "KNOB":
            mark(front, pin, x-1.5, y, 1., "r")
        elif part == "CHG":
            label = {"GND": "OUT–"}.get(pin, pin.replace("-", "–"))
            mark(front, label, x, y+(2.95 if pin.startswith("BAT") else 1.6), .85)
        elif part == "PWR":
            for side in (front, back):
                mark(side, power[pin], x, y-1.95, .86)
        elif part == "BOOST":
            mark(back, pin, x, y+2.25, 1.)
        elif part == "IN":
            label = pin if pin == "SW2" else "BOOST "+pin.replace("-", "–")
            mark(back, label, x+1.8, y, 1., "r")
        elif part == "CAM":
            mark(back, camera[pin], x, 23.55, 1.1, "l", 90)
            back.append(Polygon([(x-.5, 24.), (x+.5, 24.), (x, 24.9)]))
        elif part == "LT":
            mark(back, pin.replace("-", "–"), x, y+1.83, .83)
    mark(back, "BOOST", xy["BOOST.GND"][0]+2., xy["BOOST.GND"][1], 1.1, "r")
    mark(back, "CAM", 4., 23.55, 1.1, "l", 90)
    mark(back, "LIGHT", xy["LT.13"][0]-1.6, xy["LT.13"][1], 1., "l")
    for ref, value in (("R1", "1k"), ("R2", "100"), ("R3", "100")):
        x, y = xy[ref+".1"]
        y2 = xy[ref+".2"][1]
        mark(back, value, x, (y+y2)/2, .74)
        mark(back, ref, x-.7 if ref == "R1" else x, y2+1.55, .85)
    x, y = xy["Q1.E"]
    mark(back, "Q1", x+1.25, y, 1., "r")
    return front, back

front, back = assembly_legends()
