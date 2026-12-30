#!/usr/bin/env python3
"""Local USB-to-browser bridge. macOS/POSIX; Python standard library only."""
import argparse
import collections
import glob
import json
import math
import os
from pathlib import Path
import select
import signal
import termios
import threading
import time
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

ROOT = Path(__file__).resolve().parent
G = 9.80665

def norm(v):
    return math.sqrt(sum(x*x for x in v))

def unit(v):
    n = norm(v)
    return [x/n for x in v] if n > 1e-9 else [0., 0., 1.]

def cross(a, b):
    return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]

class Motion:
    """Gyro-predicted gravity direction with accelerometer correction; no yaw claim."""
    def __init__(self):
        self.gravity = None
        self.ms = None
        self.bias = [0., 0., 0.]

    def update(self, a, gyro, ms):
        dt = ((ms-self.ms) & 0xffffffff)/1000 if self.ms is not None else 0
        if self.gravity is None or not 0 < dt < .2:
            self.gravity = unit(a)
        else:
            # Gravity rotates opposite the board's rotation, in board coordinates.
            omega = [math.radians(gyro[i]-self.bias[i]) for i in range(3)]
            delta = cross(self.gravity, omega)
            predicted = unit([self.gravity[i]+delta[i]*dt for i in range(3)])
            confidence = max(0., 1-abs(norm(a)-G)/(G*.20))
            weight = (1-math.exp(-dt/.35))*confidence
            measured = unit(a)
            self.gravity = unit([(1-weight)*predicted[i]+weight*measured[i] for i in range(3)])
            if norm(gyro) < 2.5 and abs(norm(a)-G) < .15:
                b = 1-math.exp(-dt/12)
                self.bias = [(1-b)*self.bias[i]+b*gyro[i] for i in range(3)]
        self.ms = ms
        x,y,z = self.gravity
        linear = [a[i]-G*self.gravity[i] for i in range(3)]
        return dict(gravity=self.gravity[:], roll=math.degrees(math.atan2(y,z)),
                    pitch=math.degrees(math.atan2(-x,math.hypot(y,z))),
                    linear=linear, acceleration=norm(a), movement=norm(linear),
                    angular_speed=norm([gyro[i]-self.bias[i] for i in range(3)]))

class Bridge:
    def __init__(self, port_pattern):
        self.pattern = port_pattern
        self.lock = threading.Condition()
        self.port = None
        self.connected = False
        self.message = 'Looking for the Arduino USB connection…'
        self.sensors = {}
        self.filters = {}
        self.last = 0
        self.scan = {}
        self.times = collections.deque(maxlen=100)
        self.version = 0

    def snapshot(self):
        with self.lock:
            now = time.monotonic()
            age = now-self.last if self.last else None
            sensors=[]
            for key in sorted(self.sensors):
                s=self.sensors[key].copy()
                s['age_ms']=round((now-s.pop('_seen'))*1000)
                s['live']=self.connected and s['ok'] and s['age_ms']<750
                sensors.append(s)
            rate=(len(self.times)-1)/(self.times[-1]-self.times[0]) if len(self.times)>1 else 0
            return dict(connected=self.connected, streaming=self.connected and age is not None and age<1,
                        message=self.message, port=self.port, age_ms=round(age*1000) if age is not None else None,
                        rate=round(rate,1) if self.connected and age is not None and age<1 else 0,
                        sensors=sensors, scan=self.scan, version=self.version)

    def ingest(self, d):
        if not isinstance(d,dict):return
        if d.get('type')=='status':
            with self.lock:
                self.scan=d
                if not d.get('mux'):
                    self.message='Mux not detected. Connect its input to the UNO R4 Qwiic socket.'
                elif not d.get('count'):
                    self.message='Mux connected. Check each stick is on its own numbered mux port.'
            return
        if d.get('type')!='sample' or not isinstance(d.get('sensors'),list): return
        ms=d.get('ms')
        if not isinstance(ms,int) or not 0<=ms<=0xffffffff: return
        now=time.monotonic()
        with self.lock:
            self.last=now
            self.times.append(now)
            seen=set()
            for s in d['sensors'][:16]:
                if not isinstance(s,dict):continue
                channel,address=s.get('channel'),s.get('address')
                if not isinstance(channel,int) or not 0<=channel<=7 or address not in (106,107):continue
                key=f'{channel}:{address}'
                seen.add(key)
                if not s.get('ok'):
                    if key in self.sensors:self.sensors[key]['ok']=False
                    continue
                a,g=s.get('a'),s.get('g')
                if not all(isinstance(v,list) and len(v)==3 and all(isinstance(x,(int,float)) and math.isfinite(x) and abs(x)<10000 for x in v) for v in (a,g)):
                    if key in self.sensors:self.sensors[key]['ok']=False
                    continue
                motion=self.filters.setdefault(key,Motion()).update(a,g,ms)
                self.sensors[key]=dict(key=key,channel=channel,address=address,ok=True,a=a,g=g,ms=ms,_seen=now,**motion)
            for key in self.sensors:
                if key not in seen:self.sensors[key]['ok']=False
            live=sum(s.get('ok',False) and now-s['_seen']<.75 for s in self.sensors.values())
            if live:self.message=f'{live} sensor'+('s' if live!=1 else '')+' streaming over USB'
            self.version+=1
            self.lock.notify_all()

    def run(self):
        while True:
            fd=None
            try:
                ports=sorted(glob.glob(self.pattern))
                if not ports:raise OSError('Arduino unplugged. Reconnect its USB cable; the dashboard will reconnect automatically.')
                if len(ports)>1:raise OSError('Multiple USB modems found. Set DOCK_PORT or use --port with the Arduino device path.')
                self.port=ports[0]
                fd=os.open(self.port,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK)
                attrs=termios.tcgetattr(fd)
                attrs[0]=0;attrs[1]=0;attrs[2]=termios.CS8|termios.CREAD|termios.CLOCAL;attrs[3]=0
                attrs[4]=attrs[5]=termios.B115200
                attrs[6][termios.VMIN]=0;attrs[6][termios.VTIME]=0
                termios.tcsetattr(fd,termios.TCSANOW,attrs)
                with self.lock:
                    self.connected=True;self.message='Arduino connected. Waiting for sensor data…'
                    self.filters={};self.times.clear();self.last=0
                buf=b'';last_bytes=time.monotonic()
                while True:
                    if select.select([fd],[],[],.2)[0]:
                        chunk=os.read(fd,8192)
                        if not chunk:raise OSError('Arduino disconnected. Waiting to reconnect…')
                        last_bytes=time.monotonic();buf+=chunk
                        while b'\n' in buf:
                            line,buf=buf.split(b'\n',1)
                            if len(line)>8192:continue
                            try:self.ingest(json.loads(line))
                            except (ValueError,TypeError,KeyError):pass
                        if len(buf)>16384:buf=b''
                    if time.monotonic()-last_bytes>5:raise OSError('Arduino is not sending data. Retrying the USB connection…')
            except (OSError,termios.error) as error:
                with self.lock:
                    self.connected=False;self.message=str(error);self.version+=1;self.lock.notify_all()
            finally:
                if fd is not None:os.close(fd)
            time.sleep(1)

class Handler(SimpleHTTPRequestHandler):
    def __init__(self,*args,**kwargs):super().__init__(*args,directory=str(ROOT/'web'),**kwargs)
    def log_message(self,*args):pass
    def end_headers(self):
        self.send_header('Cache-Control','no-store')
        self.send_header('X-Content-Type-Options','nosniff')
        super().end_headers()
    def do_GET(self):
        if self.path=='/api/state':
            body=json.dumps(self.server.bridge.snapshot()).encode()
            self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
        elif self.path=='/events':
            self.send_response(200);self.send_header('Content-Type','text/event-stream');self.end_headers()
            try:
                while True:
                    state=self.server.bridge.snapshot()
                    self.wfile.write(('data: '+json.dumps(state)+'\n\n').encode());self.wfile.flush()
                    with self.server.bridge.lock:self.server.bridge.lock.wait(timeout=.25)
            except (BrokenPipeError,ConnectionResetError,ConnectionAbortedError):pass
        else:super().do_GET()

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--port',default=os.environ.get('DOCK_PORT') or '/dev/cu.usbmodem*')
    parser.add_argument('--http-port',type=int,default=8766)
    args=parser.parse_args()
    bridge=Bridge(args.port)
    server=ThreadingHTTPServer(('127.0.0.1',args.http_port),Handler)
    server.daemon_threads=True;server.bridge=bridge
    threading.Thread(target=bridge.run,daemon=True).start()
    print(f'Dock sensors: http://127.0.0.1:{args.http_port}',flush=True)
    try:server.serve_forever()
    except KeyboardInterrupt:pass
    finally:server.server_close()

if __name__=='__main__':main()
