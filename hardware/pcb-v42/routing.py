pads, holes, label = [], [], []           # pads: name, net, x, y, sx, sy, drill
def pad(name, net, x, y, sx=2.0, sy=1.7, d=1.0): pads.append((name, net, x, y, sx, sy, d))
def hole(x, y, d=1.1): holes.append((x, y, d))

# ---- ESP32-S3, USB at the top. The signal row is on the right.
SX = 27.5; sy = lambda i: 86.92 - P * i
ROW = ["GND", "5V", None, "SCK", "SDA", "A0", "RST", "CS", None, None, "SW", "DT", "CLK",
       "DIN", "BCLK", "LRC", "MSD", "MWS", "MSCK", None, "3V3", "3V3"]
for i, net in enumerate(ROW):
    if net is None: hole(SX, sy(i), 1.0)
    else: pad(f"S3.{i}", net, SX, sy(i), 1.55 if 13 <= i <= 21 else 2.2, 1.5 if i >= 20 else 1.6)
CAMNET = {15: "CCS", 16: "CCLK", 17: "CDAT", 18: "CCMD"}   # the camera link; the rest of this row only holds the board
# DevKitC-1 J3, counted from the USB end. Connect all three ground pins.
for i in range(22):
    net = "GND" if i in (0, 1, 21) else CAMNET.get(i, f"nc_b{i}")
    size = (1.90, 1.90) if net == "GND" else (1.50, 1.70)
    pad(f"S3.b{i}", net, SX - 25.4, sy(i), *size)

JX, MX = 31.6, 35.2
for net, y in zip(["GND", "3V3", "3V3", "SCK", "SDA", "A0", "RST", "CS"], [sy(i) for i in range(8)]):
    pad("TFT." + ("LED" if y == sy(1) else net), net, JX, y, 2.0, 1.6)
AMP = 50.4
for k, net in enumerate(["LRC", "BCLK", "DIN", "GAIN", "SD", "GND", "3V3"]):
    pad("AMP." + net, net, MX, AMP - P * k, 2.1 if net=="GND" else 1.55, 1.95 if net=="GND" else 1.6)
# Six individually soldered leads on 2 mm pitch between the display and encoder.
MIC_Y = 28.0
mic_x = {net: round(30.65 + 2*k,2) for k,net in enumerate(("3V3", "GND", "LR", "MSCK", "MWS", "MSD"))}
for net,x in mic_x.items(): pad("MIC."+net, "GND" if net == "LR" else net, x, MIC_Y, 1.65, 1.8)
KX, KY, EX = W / 2, 12.5, W / 2 + 13.0    # knob centre, knob board pins
for k, net in enumerate(["CLK", "DT", "SW", "3V3", "GND"]): pad("KNOB." + net, net, EX, KY + 2 * P - P * k, 2.0, 1.6)
CX = 42.3                                 # charger centre
for net, dx in (("GND", -7), ("BAT-", -4.46), ("BAT+", 4.46), ("OUT+", 7)): pad("CHG." + net, net, CX + dx, 63.5, 1.9, 1.9)
for name, net, x in (("PWR.GND", "GND", 35.3), ("PWR.BAT-", "BAT-", 38.8), ("PWR.BAT+", "BAT+", 42.3), ("PWR.OUT+", "OUT+", 45.8)):
    pad(name, net, x, 60.0, 2.2, 2.0, 1.2)
pad("BOOST.5V", "5V", 35.0, 80.0, 2.4, 2.4, 1.2); pad("BOOST.GND", "GND", 38.0, 80.0, 2.4, 2.4, 1.2)
for name, net, y in (("IN.SW2", "VSW", 68.0), ("IN.IN+", "VSW", 71.5), ("IN.IN-", "GND", 75.0)): pad(name, net, 40.6, y, 2.2, 2.0, 1.2)
# camera cable, and the scan lights' wires above it. Both leave through the barrier's window, clear of the battery
CAMX = {"CCMD": 6.6, "CDAT": 8.4, "CCLK": 10.2, "CCS": 13.94}
for net, x in CAMX.items(): pad("CAM." + net, net, x, 34.2, 1.46, 1.46, .8)
pad("CAM.GND", "GND", 12.06, 34.2, 1.56, 1.6, 1.0)
pad("CAM.5V", "5V", 22.6, 34.2, 1.8, 1.5, 1.0)
for name, net, x in (("LT.13", "LIT", 15.25), ("LT.L-", "LK", 17.2), ("LT.L2", "LA2", 19.15), ("LT.L1", "LA1", 21.1)): pad(name, net, x, 36.7, 1.5, 2.0, .8)
# surface parts on the copper side (drill 0): 1206 resistors and a SOT-23 transistor
for name, low, high, x in (("R1", "LIT", "LB", 15.25), ("R2", "LA2", "5V", 19.15), ("R3", "LA1", "5V", 21.1)):
    pad(name + ".1", low, x, 40.0, 1.5, 1.2, 0); pad(name + ".2", high, x, 43.1, 1.5, 1.2, 0)
pad("Q1.B", "LB", 15.25, 47.0, .8, 1.0, 0); pad("Q1.E", "GND", 17.15, 47.0, .8, 1.0, 0); pad("Q1.C", "LK", 16.2, 44.9, .8, 1.0, 0)
# Rotate the radial capacitor on its 3.5 mm lead pitch to free the cable exit.
C1 = (46.35, 28.6)
pad("C1.+", "3V3", 47.022, 26.984, 1.55, 1.8)
pad("C1.-", "GND", 45.678, 30.216, 1.55, 1.8)
MOUNT = [(5.0, 5.0), (W - 5.0, 5.0), (49.6, 59.3)]
for x, y in MOUNT: hole(x, y, 2.2)

# ---- tracks (net, width, points). Corners are rounded afterwards.
T = []
TRACK, SPACE = .45, .80
def t(net, *p, r=0.9): T.append((net, TRACK, p, r))
for i in range(3, 8): t(ROW[i], (SX, sy(i)), (JX, sy(i)))
g14 = (sy(1) - .8 + sy(2) + .5) / 2       # the way out between pins 5V and 14
t("3V3", (SX, sy(20)), (24.6, sy(20)), (24.6, g14), (29.6, g14), (30.72, sy(2)), (JX, sy(2)))
t("3V3", (JX, sy(2)), (JX, sy(1)))
# Encoder signals follow the edge outside the audio bus.
t("SW", (SX,sy(10)), (31.43,sy(10)), (31.43,56.96), (50.86,56.96), (50.86,KY), (EX,KY))
t("DT", (SX,sy(11)), (30.15,sy(11)), (30.15,55.68), (49.6,55.68), (49.6,KY+P), (EX,KY+P))
t("CLK", (SX,sy(12)), (30.15,54.4), (48.34,54.4), (48.34,KY+2*P), (EX,KY+2*P))
# With the amplifier's terminal on the right, LRC is at the top. Loop the
# data and bit clock around the top of the header to keep firmware unchanged.
t("DIN", (SX,sy(13)), (28.2,sy(13)), (29.4,53.12), (38.1,53.12), (38.1,AMP-2*P), (MX,AMP-2*P))
t("BCLK", (SX,sy(14)), (29.7,sy(14)), (31.1,51.84), (36.8,51.84), (36.8,AMP-P), (MX,AMP-P), r=.55)
t("LRC", (SX,sy(15)), (30.1,sy(15)), (33.6,50.1), (MX,AMP))
t("MSD", (SX, sy(16)), (32.15, sy(16)), (32.15, 39.14), (32.15, 34.2), (33.95, 32.4), (38.39, 32.4), (mic_x["MSD"], 30.14), (mic_x["MSD"], MIC_Y), r=.4)
t("MWS", (SX, sy(17)), (30.89, sy(17)), (30.89, 40.4), (30.89, 33.67), (33.55, 31.01), (37.13, 31.01), (mic_x["MWS"], 29.49), (mic_x["MWS"], MIC_Y), r=.4)
t("MSCK", (SX, sy(18)), (29.63, 39.95), (29.63, 33.14), (33.15, 29.62), (35.37, 29.62), (mic_x["MSCK"], 28.34), (mic_x["MSCK"], MIC_Y), r=.4)
t("3V3", (SX, sy(21)), (28.38, 31.2), (28.38, 29.5), (29.3, 27.5), (29.3, 24.24), (31.3, 22.24),
  (42.278, 22.24), (47.022, 26.984), (47.022, 32.0), (43.862, AMP-6*P), (MX, AMP-6*P))
t("3V3", (29.3, 26.4), (mic_x["3V3"], MIC_Y))
t("3V3", (MX, 22.24), (MX, 16.86), (37.9, KY-P), (EX, KY-P))
# Run the boost feed above TFT ground to retain full annular rings.
t("5V", (35, 80), (35, 86.3), (33, 88.29), (30.6, 88.29), (29.55, 87.25), (29.55, 85.65), (28.36, sy(1)), (SX, sy(1)))
t("5V", (SX, sy(1)), (24.3, sy(1)), (22.8, sy(1)-1.5), (22.8, 34.2))
# Camera fanout. Interleave the clock return and chip select on the cable.
for i, net in CAMNET.items():
    x, y = CAMX[net], sy(i)
    bend = min(y-35.7, x-4)
    t(net, (SX-25.4, y), (x-bend, y), (x, y-bend), (x, 34.2))
t("GND", (2.1, sy(21)), (3.28, sy(21)), (4.86, 32.925), (23.55, 32.925))
t("VSW", (40.6, 68.0), (40.6, 71.5))
t("LIT", (15.25, 36.7), (15.25, 40.0)); t("LB", (15.25, 43.1), (15.11, 43.55), (15.11, 46.5), (15.25, 47.0))
t("LK", (16.42, 44.9), (17.2, 43.7), (17.2, 36.7), r=.3); t("LA2", (19.15, 36.7), (19.15, 40.0)); t("LA1", (21.1, 36.7), (21.1, 40.0))
t("5V", (19.15, 43.1), (19.15, 44.7), (22.8, 44.7)); t("5V", (21.1, 43.1), (21.1, 44.7))
t("OUT+", (49.3, 63.5), (45.8, 60.0)); t("BAT+", (46.76, 63.5), (42.3, 60.0)); t("BAT-", (37.84, 63.5), (38.8, 60.0))

t("GND", (2.1, sy(21)), (.825, sy(21)), (.825, sy(1)), (2.1, sy(1)), r=.5)
t("GND", (12.06, 32.925), (12.06, 34.2))
t("GND", (52.13, 8), (52.13, 64))
