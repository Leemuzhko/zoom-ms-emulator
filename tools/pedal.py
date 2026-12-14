"""Drive the emulated pedal by name, for agents and scripts: no clicks, no real-time races.

All times are pedal time (the emulator runs slower than real time); every call waits for the emulator.

Python:
    from pedal import Pedal
    with Pedal('ms', ['run/zc70/129_main_OS.bin', '-loadflash', 'run/zc70/zcimg.bin', '-flashfast']) as p:
        p.wait(6000)              # boot
        p.press('2 MEMORY')       # a key or an encoder push, by its name in tools/boards/<board>.json
        p.turn('1 MENU', +4)      # encoder detents, + / -
        p.snap('menu.png')        # PNG of the screen
        print(p.time_ms, p.gpio_out(48))

Script (one command per line, '#' comments), the same commands:
    python tools/pedal.py --board ms --script steps.txt -- run/zc70/129_main_OS.bin -loadflash run/zc70/zcimg.bin -flashfast
      wait 6000 | press NAME [ms] | turn NAME STEPS | snap FILE.png | pin PIN LEVEL | adc VALUE | names
      knob NAME 0..255 | switch NAME POSITION
      sysex HEX [ms]  (USB-MIDI; add -usb to the c6xboot arguments; prints the pedal's replies)

Names: the keys' "name", the encoders' "name" (turn) and "<encoder name> push" (press) from the board file."""
import argparse, json, os, queue, subprocess, sys, threading
from pathlib import Path

HERE = Path(__file__).resolve().parent
EXE = HERE.parent / 'build' / ('c6xboot.exe' if os.name == 'nt' else 'c6xboot')


class Pedal:
    def __init__(self, board, args, exe=EXE):
        self.board = json.loads((HERE / 'boards' / (board + '.json')).read_text(encoding='utf-8'))
        self.keys = {k['name'].lower(): k['pin'] for k in self.board.get('keys', [])}
        self.encs = {e['name'].lower(): e for e in self.board.get('encoders', [])}
        for e in self.board.get('encoders', []):
            if 'push' in e:
                self.keys[(e['name'] + ' push').lower()] = e['push']
        self.knobs = {k['name'].lower(): k['ch'] for k in self.board.get('knobs', [])}
        self.switches = {w['name'].lower(): w for w in self.board.get('switches', [])}
        cmd = [str(exe), args[0], *self.board.get('args', []), *args[1:], '-q', '-live']
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                  text=True, bufsize=1)
        self.q = queue.Queue()
        self.time_ms, self.gpio = 0.0, [0] * 10
        self.midi_in = []                                  # messages the pedal sent over USB-MIDI (hex)
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.p.stdout:
            f = line.split()
            if not f:
                continue
            if f[0] == 'G':
                self.time_ms = float(f[1]); self.gpio = [int(x, 16) for x in f[2:12]]
            elif f[0] in ('W', 'S'):
                self.q.put(f)
            elif f[0] == 'MIDI' and '<-' in f:
                self.midi_in.append(' '.join(f[f.index('<-') + 1:]))
        self.q.put(['EOF'])

    def _send(self, s):
        self.p.stdin.write(s + '\n'); self.p.stdin.flush()

    def _expect(self, tag):
        while True:
            f = self.q.get()
            if f[0] == 'EOF':
                raise RuntimeError('emulator stopped')
            if f[0] == tag:
                return f

    def pin(self, name):
        n = name.lower()
        if n in self.keys:
            return self.keys[n]
        if n.isdigit():
            return int(n)
        raise KeyError('no key %r; names: %s' % (name, ', '.join(sorted(self.keys))))

    def wait(self, ms):
        """let ms of pedal time pass"""
        self._send('w %d' % ms); self._expect('W')

    def press(self, name, ms=150, settle=400):
        """hold a key ms (pedal time), then let settle ms pass"""
        self._send('h %d %d' % (self.pin(name), ms)); self.wait(ms + settle)

    def turn(self, name, steps, gap=60, settle=400):
        """steps detents, one at a time gap ms apart (a firmware that polls its encoders misses faster ones)"""
        e = self.encs[name.lower()]
        for _ in range(abs(steps)):
            self._send('t %d %d %d' % (e['a'], e['b'], 1 if steps > 0 else -1)); self.wait(gap)
        self.wait(settle)

    def set_pin(self, pin, level):
        self._send('p %d %d' % (pin, level)); self.wait(1)

    def knob(self, name, value):
        """an analog knob (board 'knobs'), 0..255"""
        self._send('k %d %d' % (self.knobs[name.lower()], value)); self.wait(100)

    def switch(self, name, position):
        """a multi-contact switch (board 'switches') to a named position"""
        w = self.switches[name.lower()]
        lv = {k.lower(): v for k, v in w['positions'].items()}[position.lower()]
        for pin, l in zip(w['pins'], lv):
            self._send('p %d %d' % (pin, l))
        self.wait(200)

    def adc(self, value):
        self._send('a %d' % value)

    def sysex(self, hexstr, wait_ms=1000):
        """send a SysEx over USB-MIDI (start the emulator with -usb), return the pedal's messages within wait_ms"""
        n = len(self.midi_in)
        self._send('x ' + hexstr.replace(' ', '')); self.wait(wait_ms)
        return self.midi_in[n:]

    def snap(self, path):
        path = os.path.abspath(path)
        self._send('s ' + path); self._expect('S')
        return path

    def gpio_out(self, pin):
        return (self.gpio[pin >> 5] >> (pin & 31)) & 1

    def names(self):
        return {'keys': sorted(self.keys), 'encoders': sorted(self.encs), 'knobs': sorted(self.knobs),
                'switches': {n: sorted(w['positions']) for n, w in self.switches.items()}}

    def close(self):
        try:
            self._send('q'); self.p.wait(5)
        except Exception:
            self.p.kill()

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()


def run_script(p, lines):
    for raw in lines:
        line = raw.split('#', 1)[0].strip()
        if not line:
            continue
        w = line.split()
        c = w[0].lower()
        if c == 'wait': p.wait(int(w[1]))
        elif c == 'press':
            ms = int(w[-1]) if len(w) > 2 and w[-1].isdigit() else 150
            p.press(' '.join(w[1:-1] if len(w) > 2 and w[-1].isdigit() else w[1:]), ms)
        elif c == 'turn': p.turn(' '.join(w[1:-1]), int(w[-1]))
        elif c == 'snap': print('snap', p.snap(w[1]))
        elif c == 'pin': p.set_pin(int(w[1]), int(w[2]))
        elif c == 'adc': p.adc(int(w[1]))
        elif c == 'knob': p.knob(' '.join(w[1:-1]), int(w[-1]))
        elif c == 'switch': p.switch(w[1], ' '.join(w[2:]))
        elif c == 'names': print(json.dumps(p.names()))
        elif c == 'sysex':
            for m in p.sysex(w[1], int(w[2]) if len(w) > 2 else 1000): print('  <-', m)
        else: raise ValueError('unknown command: ' + line)
        print('%8.0f ms  %s' % (p.time_ms, line), flush=True)


def main():
    argv = sys.argv[1:]
    rest = argv[argv.index('--') + 1:] if '--' in argv else []
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--board', default='ms')
    ap.add_argument('--script', help='command file; - for stdin')
    a = ap.parse_args(argv[:argv.index('--')] if '--' in argv else argv)
    if not rest:
        sys.exit('give the c6xboot arguments after --')
    with Pedal(a.board, rest) as p:
        src = sys.stdin if not a.script or a.script == '-' else open(a.script, encoding='utf-8')
        run_script(p, src)


if __name__ == '__main__':
    main()
