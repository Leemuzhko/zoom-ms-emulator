"""Window for c6xboot -live: the pedal's screen, its keys, encoders and LEDs.

    python tools/gui.py --board ms  -- run/stock70/129_main_OS.bin -flashfast
    python tools/gui.py --board a3  -- run/a3/boot.bin -loadflash run/a3/flash.bin -flashfast
    python tools/gui.py --board g3n -- run/g3n/boot.bin -loadflash run/g3n/dump.bin -flashfast

Everything after "--" goes to c6xboot (the board file adds its own options, e.g. -board g3n). The panel comes
from tools/boards/<board>.json. Keys: click = press while the button is held. Encoders: < and > buttons or the
mouse wheel over the knob, one detent each; "push" presses the knob. Snapshot saves the screen as a PNG in the
working folder. Standard library only (tkinter)."""
import argparse, json, os, queue, subprocess, sys, threading, time
import tkinter as tk
from pathlib import Path

HERE = Path(__file__).resolve().parent
EXE = HERE.parent / 'build' / ('c6xboot.exe' if os.name == 'nt' else 'c6xboot')
SCALE = 3


class Emu:
    def __init__(self, args):
        self.p = subprocess.Popen([str(EXE), *args, '-q', '-live'], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL, text=True, bufsize=1)
        self.q = queue.Queue()
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        for line in self.p.stdout:
            if line[:2] in ('F ', 'G '):
                self.q.put(line.split())
        self.q.put(['EOF'])

    def send(self, cmd):
        try:
            self.p.stdin.write(cmd + '\n')
            self.p.stdin.flush()
        except OSError:
            pass

    def stop(self):
        self.send('q')
        try:
            self.p.wait(3)
        except subprocess.TimeoutExpired:
            self.p.kill()


class App:
    def __init__(self, root, board, emu):
        self.root, self.board, self.emu = root, board, emu
        root.title('c6x emulator: ' + board['name'])
        root.configure(bg='#202020')
        self.canvas = tk.Canvas(root, width=128 * SCALE, height=64 * SCALE, bg='#c8d8c0', highlightthickness=0)
        self.canvas.grid(row=0, column=0, padx=8, pady=8)
        self.img = None
        self.status = tk.Label(root, text='starting...', fg='#c0c0c0', bg='#202020', anchor='w')
        self.status.grid(row=5, column=0, sticky='we', padx=8)

        leds = tk.Frame(root, bg='#202020'); leds.grid(row=1, column=0, sticky='w', padx=8)
        self.leds = []
        for led in board.get('leds', []):
            c = tk.Canvas(leds, width=14, height=14, bg='#202020', highlightthickness=0)
            dot = c.create_oval(2, 2, 12, 12, fill='#400000', outline='')
            c.pack(side='left'); tk.Label(leds, text=led['name'], fg='#a0a0a0', bg='#202020').pack(side='left', padx=(2, 10))
            self.leds.append((led, c, dot))

        encs = tk.Frame(root, bg='#202020'); encs.grid(row=2, column=0, sticky='w', padx=8, pady=4)
        for e in board.get('encoders', []):
            f = tk.Frame(encs, bg='#303030', padx=4, pady=4); f.grid(row=0, column=e['col'], padx=3)
            lab = tk.Label(f, text=e['name'], fg='white', bg='#303030'); lab.pack()
            r = tk.Frame(f, bg='#303030'); r.pack()
            tk.Button(r, text='<', width=2, command=lambda e=e: self.turn(e, -1)).pack(side='left')
            tk.Button(r, text='>', width=2, command=lambda e=e: self.turn(e, 1)).pack(side='left')
            for w in (f, lab):
                w.bind('<MouseWheel>', lambda ev, e=e: self.turn(e, 1 if ev.delta > 0 else -1))
            if 'push' in e:
                self.key_button(f, 'push', e['push']).pack(fill='x')

        keys = tk.Frame(root, bg='#202020'); keys.grid(row=3, column=0, sticky='w', padx=8, pady=4)
        for k in board.get('keys', []):
            self.key_button(keys, k['name'], k['pin']).grid(row=k.get('row', 1), column=k.get('col', 0),
                                                           columnspan=k.get('colspan', 1), sticky='we', padx=2, pady=2)
        ana = tk.Frame(root, bg='#202020'); ana.grid(row=7, column=0, sticky='w', padx=8, pady=4)
        for i, k in enumerate(board.get('knobs', [])):
            sc = tk.Scale(ana, from_=255, to=0, label=k['name'], length=90, bg='#303030', fg='white',
                          command=lambda v, ch=k['ch']: self.emu.send('k %d %d' % (ch, int(float(v)))))
            sc.set(128); sc.grid(row=0, column=i, padx=2)
        for j, w in enumerate(board.get('switches', [])):
            var = tk.StringVar(value=list(w['positions'])[0])
            def pick(_=None, w=w, var=var):
                for pin, lvl in zip(w['pins'], w['positions'][var.get()]): self.emu.send('p %d %d' % (pin, lvl))
            tk.Label(ana, text=w['name'], fg='white', bg='#202020').grid(row=1 + j, column=0, sticky='e')
            tk.OptionMenu(ana, var, *w['positions'], command=pick).grid(row=1 + j, column=1, columnspan=3, sticky='w')
        tools = tk.Frame(root, bg='#202020'); tools.grid(row=4, column=0, sticky='w', padx=8, pady=4)
        tk.Button(tools, text='Snapshot', command=self.snap).pack(side='left')
        if board.get('note'):
            tk.Label(root, text=board['note'], fg='#808080', bg='#202020', wraplength=420, justify='left').grid(
                row=6, column=0, sticky='w', padx=8, pady=(0, 8))
        self.t0, self.ms0 = time.time(), None
        root.protocol('WM_DELETE_WINDOW', self.close)
        root.after(30, self.pump)

    def key_button(self, parent, text, pin):
        b = tk.Button(parent, text=text)
        b.bind('<ButtonPress-1>', lambda ev: self.emu.send('p %d 0' % pin))
        b.bind('<ButtonRelease-1>', lambda ev: self.emu.send('p %d 1' % pin))
        return b

    def turn(self, e, d):
        self.emu.send('t %d %d %d' % (e['a'], e['b'], d))

    def snap(self):
        name = time.strftime('snap_%H%M%S.png')
        self.emu.send('s ' + name)
        self.status.config(text='saved ' + os.path.abspath(name))

    def frame(self, w, h, hexs):
        bits = bytes.fromhex(hexs)
        on, off = b'\x10\x18\x10', b'\xc8\xd8\xc0'
        row = []
        for y in range(h):
            line = b''.join(on if bits[(y * w + x) >> 3] & (0x80 >> ((y * w + x) & 7)) else off for x in range(w))
            line = b''.join(line[i:i + 3] * SCALE for i in range(0, len(line), 3))
            row.append(line * SCALE)
        ppm = b'P6 %d %d 255\n' % (w * SCALE, h * SCALE) + b''.join(row)
        self.img = tk.PhotoImage(data=ppm, format='PPM')
        self.canvas.config(width=w * SCALE, height=h * SCALE)
        self.canvas.delete('all')
        self.canvas.create_image(0, 0, image=self.img, anchor='nw')

    def gpio(self, parts):
        ms = float(parts[1]); out = [int(x, 16) for x in parts[2:7]]
        for led, c, dot in self.leds:
            v = (out[led['pin'] >> 5] >> (led['pin'] & 31)) & 1
            c.itemconfig(dot, fill='#ff3030' if v == led.get('on', 1) else '#400000')
        if self.ms0 is None:
            self.ms0, self.t0 = ms, time.time()
        real = time.time() - self.t0
        speed = (ms - self.ms0) / 1000.0 / real if real > 1 else 0
        self.status.config(text='pedal time %.1f s   speed %.2fx real time' % (ms / 1000.0, speed))

    def pump(self):
        latest_f = latest_g = None
        try:
            while True:
                m = self.emu.q.get_nowait()
                if m[0] == 'F': latest_f = m
                elif m[0] == 'G': latest_g = m
                elif m[0] == 'EOF':
                    self.status.config(text='emulator stopped'); return
        except queue.Empty:
            pass
        if latest_f: self.frame(int(latest_f[1]), int(latest_f[2]), latest_f[3])
        if latest_g: self.gpio(latest_g)
        self.root.after(30, self.pump)

    def close(self):
        self.emu.stop()
        self.root.destroy()


def main():
    argv = sys.argv[1:]
    rest = argv[argv.index('--') + 1:] if '--' in argv else []
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--board', default='ms', help='tools/boards/<board>.json')
    a = ap.parse_args(argv[:argv.index('--')] if '--' in argv else argv)
    board = json.loads((HERE / 'boards' / (a.board + '.json')).read_text(encoding='utf-8'))
    if not rest:
        sys.exit('give the c6xboot arguments after --')
    emu = Emu(rest[:1] + board.get('args', []) + rest[1:])   # c6xboot takes the image as its first argument
    root = tk.Tk()
    App(root, board, emu)
    root.mainloop()


if __name__ == '__main__':
    main()
