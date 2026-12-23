pads, holes, label = [], [], []           # pads: name, net, x, y, sx, sy, drill
def pad(name, net, x, y, sx=2.0, sy=1.7, d=1.0): pads.append((name, net, x, y, sx, sy, d))
def hole(x, y, d=1.1): holes.append((x, y, d))

# ---- ESP32-S3, USB at the top. The signal row is on the right.
SX = 27.5; sy = lambda i: 84.7 - P * i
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
AMP = 50.9
for k, net in enumerate(["3V3", "GND", None, None, "DIN", "BCLK", "LRC"]):
    if net is None: hole(MX, AMP - P * k, 1.0)
    else: pad("AMP." + net, net, MX, AMP - P * k, 1.55, 1.6)
# Six individually soldered leads on 2 mm pitch between the display and encoder.
MIC_Y = 28.0
mic_x = {net: round(30.65 + 2*k,2) for k,net in enumerate(("3V3", "GND", "LR", "MSCK", "MWS", "MSD"))}
for net,x in mic_x.items(): pad("MIC."+net, "GND" if net == "LR" else net, x, MIC_Y, 1.65, 1.8)
KX, KY, EX = W / 2, 12.5, W / 2 + 17.6    # knob centre, knob board pins
for k, net in enumerate(["CLK", "DT", "SW", "3V3", "GND"]): pad("KNOB." + net, net, EX, KY + 2 * P - P * k, 2.0, 1.6)
CX = 42.3                                 # charger centre
for net, dx in (("OUT+", -7), ("BAT+", -3.5), ("BAT-", 3.5), ("GND", 7)): pad("CHG." + net, net, CX + dx, 63.5, 1.9, 1.9)
for name, net, x in (("PWR.OUT+", "OUT+", 35.3), ("PWR.BAT+", "BAT+", 38.8), ("PWR.BAT-", "BAT-", 42.3), ("PWR.GND", "GND", 45.8)):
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
t("SW", (SX, sy(10)), (31.43, sy(10)), (31.43, 55.69), (50.86, 55.69), (50.86, KY), (EX, KY))
t("DT", (SX, sy(11)), (30.15, sy(11)), (30.15, 54.43), (49.6, 54.43), (49.6, KY + P), (EX, KY + P))
t("CLK", (SX, sy(12)), (28.9, sy(12)), (29.95, 53.17), (48.34, 53.17), (48.34, KY + 2 * P), (EX, KY + 2 * P))
t("DIN", (SX, sy(13)), (33.87, sy(13)), (33.87, 40.74), (MX, 40.74), r=.5)
t("BCLK", (SX, sy(14)), (32.61, sy(14)), (32.61, 40.2), (33.87, 38.94), (33.87, 38.2), (MX, 38.2), r=.4)
t("LRC", (SX, sy(15)), (31.35, sy(15)), (31.35, 39.67), (32.61, 38.41), (32.61, 35.66), (MX, 35.66), r=.4)
t("MSD", (SX, sy(16)), (30.09, sy(16)), (30.09, 39.14), (31.35, 37.88), (31.35, 35), (33.95, 32.4), (38.39, 32.4), (mic_x["MSD"], 30.14), (mic_x["MSD"], MIC_Y), r=.4)
t("MWS", (SX, sy(17)), (28.83, sy(17)), (28.83, 38.61), (30.09, 37.35), (30.09, 34.47), (33.55, 31.01), (37.13, 31.01), (mic_x["MWS"], 29.49), (mic_x["MWS"], MIC_Y), r=.4)
t("MSCK", (SX, sy(18)), (27.5, 38.1), (28.83, 36.77), (28.83, 33.94), (33.15, 29.62), (35.37, 29.62), (mic_x["MSCK"], 28.34), (mic_x["MSCK"], MIC_Y), r=.4)
t("3V3", (SX, sy(21)), (29.3, sy(21) - 1.8), (29.3, 24.24), (31.3, 22.24),
  (42.278, 22.24), (47.022, 26.984), (47.022, 42.078), (38.2, AMP), (MX, AMP))
t("3V3", (29.3, 26.4), (mic_x["3V3"], MIC_Y))
t("3V3", (MX, 22.24), (MX, 16.86), (42.1, KY-P), (EX, KY-P))
# Run the boost feed above TFT ground to retain full annular rings.
t("5V", (35, 80), (35, 84.7), (33, 86.7), (30.6, 86.7), (29.55, 85.65), (29.55, 83.35), (28.36, sy(1)), (SX, sy(1)))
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
t("OUT+", (35.3, 63.5), (35.3, 60.0)); t("BAT+", (38.8, 63.5), (38.8, 60.0)); t("BAT-", (45.8, 63.5), (42.3, 60.0))

t("GND", (2.1, sy(21)), (.825, sy(21)), (.825, sy(1)), (2.1, sy(1)), r=.5)
t("GND", (12.06, 32.925), (12.06, 34.2))
t("GND", (52.13, 8), (52.13, 57))
