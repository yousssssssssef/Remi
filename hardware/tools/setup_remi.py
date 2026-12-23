#!/usr/bin/env python3
"""Sets up Remi over the USB cable: you type, it goes straight to Remi. Nothing is saved on this computer.
Run: python3 hardware/tools/setup_remi.py"""
import fcntl, getpass, glob, json, os, re, select, struct, sys, termios, time, tty, webbrowser


def settings(ssid, wpass, gkey="", email="", password=""):
    """The line Remi reads. Empty answers are left out, so he keeps what he has."""
    d = {"ssid": ssid, "wpass": wpass, "gkey": gkey, "email": email, "pass": password}
    return b"W" + json.dumps({k: v for k, v in d.items() if v}).encode() + b"\n"


class Remi:
    def __init__(self, port):
        self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        tty.setraw(self.fd)
        a = termios.tcgetattr(self.fd)
        a[4] = a[5] = termios.B115200
        a[2] = (a[2] | termios.CLOCAL) & ~termios.HUPCL
        termios.tcsetattr(self.fd, termios.TCSANOW, a)
        fcntl.ioctl(self.fd, 0x8004746C, struct.pack("i", 6))  # DTR and RTS together: doesn't restart the board
        self.buf = b""

    def send(self, data):
        while data:
            select.select([], [self.fd], [], 1)
            data = data[os.write(self.fd, data[:64]):]
            time.sleep(.01)

    def wait(self, patterns, seconds):
        """The first line that matches one of the patterns, or None."""
        end = time.time() + seconds
        while time.time() < end:
            while b"\n" in self.buf:
                line, self.buf = self.buf.split(b"\n", 1)
                line = line.decode("utf8", "replace").strip()
                if any(re.search(p, line) for p in patterns):
                    return line
            if select.select([self.fd], [], [], .2)[0]:
                try:
                    self.buf += os.read(self.fd, 4096)
                except OSError:
                    return None
        return None


def save(remi, line):
    remi.send(line)
    if not remi.wait([r"^SETUP saved"], 8):
        sys.exit("Remi didn't answer. Run this again.")
    print("\nSaved. Remi is restarting and joining your Wi-Fi...")
    line = remi.wait([r"Wi-Fi connected", r"wrong password", r"network not found"], 60)
    if line and "connected" in line:
        print("Remi is on your Wi-Fi. You're done!")
    elif line:
        sys.exit("Remi says: " + line.split(": ", 1)[-1] + ". Run this again.")
    else:
        sys.exit("Remi hasn't joined yet. Check the password, then run this again.")


def main():
    ports = glob.glob("/dev/cu.usbmodem*")
    if not ports:
        sys.exit("I can't find Remi. Check the USB cable, then run this again.")
    remi = Remi(ports[0])
    if len(sys.argv) == 3 and sys.argv[1] == "--demo":  # the sample account from demo_kitchen.mjs; he keeps his Wi-Fi password and key
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "demo-kitchen.json")) as f:
            account = json.load(f)
        return save(remi, settings(sys.argv[2], "", "", account["email"], account["password"]))
    print("\nLooking for Wi-Fi networks near Remi...")
    remi.send(b"N")
    line = remi.wait([r"^NETWORKS "], 20)
    names = json.loads(line[9:]) if line else []
    for i, n in enumerate(names, 1):
        print(f"  {i}. {n}")
    ssid = ""
    while not ssid:
        pick = input("Type the NUMBER next to your Wi-Fi, then press Return: ").strip()
        if pick.isdigit() and 0 < int(pick) <= len(names):
            ssid = names[int(pick) - 1]
        elif pick in names or pick and input(f'"{pick}" is not in the list. Use it anyway? (y/n): ').strip().lower() == "y":
            ssid = pick
    print("\nWhat you type next stays hidden. Paste with Cmd+V, then press Return.")
    wpass = getpass.getpass(f"Password for {ssid}: ")
    webbrowser.open("https://aistudio.google.com/apikey")
    gkey = getpass.getpass("Gemini key (copy it from the page that just opened; Return to skip): ").strip()
    if not re.fullmatch(r"[\w.\-]*", gkey, re.A):
        sys.exit("That doesn't look like a Gemini key. Nothing was changed.")
    email = input("Remi account email (Return to skip): ").strip()
    password = getpass.getpass("Remi account password: ") if email else ""
    save(remi, settings(ssid, wpass, gkey, email, password))


if __name__ == "__main__":
    main()
