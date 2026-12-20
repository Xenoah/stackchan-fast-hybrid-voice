"""Loopback-only control of a USB-connected StackChan microphone test."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs
from html import escape
import argparse
import secrets
import threading

SERIAL_PORT="COM4"
BAUD=115200
COMMANDS={"status":b"SC-TEST STATE\n","on":b"SC-TEST START\n","off":b"SC-TEST STOP\n"}
PREFIX=b"SC-TEST "
PAGE="""<!doctype html><html lang="ja"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>スタックチャン マイクテスト</title>
<style>
:root{color-scheme:dark;font-family:system-ui,sans-serif;background:#101820;color:#f5f7fb}
main{max-width:38rem;margin:8vh auto;padding:2rem;border:1px solid #34505c;border-radius:1.5rem;background:#182730}
small,h2{color:#9dc1cd}h1{margin:.25em 0}p{line-height:1.6}output{display:block;background:#101c23;padding:1rem;border-radius:.7rem;white-space:pre-wrap}
.actions{display:flex;gap:.7rem;flex-wrap:wrap;margin:1rem 0}button{border:none;border-radius:.75rem;font-size:1rem;font-weight:700;min-height:3rem;padding:.75rem 1rem;cursor:pointer;color:#082328;background:#95e0dc}
button[value=off]{background:#ffc4b4;color:#43201d}button[value=status]{background:#c8d6f1;color:#17283d}button:focus-visible{outline:3px solid #ffe07b;outline-offset:3px}
@media(max-width:560px){main{margin:1rem;padding:1.5rem}.actions button{flex:1 1 8rem}}
</style>
<main><small>USB 接続のテスト専用</small><h1>スタックチャン</h1>
<p>マイクをテスト中だけ有効にします。開始から25秒で自動停止し、本体の画面タップでも停止できます。</p>
<form method="post" action="/control"><input type="hidden" name="token" value="TOKEN">
<div class="actions"><button name="a" value="on">テスト開始</button><button name="a" value="off">停止</button><button name="a" value="status">状態を確認</button></div></form>
<output role="status">STATUS</output><p><small>このPC内のみ。音声や会話は保存しません。</small></p></main></html>"""

class SerialControl:
    def __init__(self,port):
        self.port=port
        self.lock=threading.Lock()
    def __call__(self,act):
        import serial
        with self.lock:
            conn=serial.Serial(port=None,baudrate=BAUD,timeout=.23,write_timeout=.6)
            conn.dtr=False
            conn.rts=False
            conn.port=self.port
            conn.open()
            try:
                # First ask for a read-only state and require the expected firmware reply.
                state=self.ask(conn,"status")
                if act=="status":return state
                return self.ask(conn,act)
            finally:conn.close()
    @staticmethod
    def ask(conn,action):
        import time
        conn.reset_input_buffer()
        conn.write(COMMANDS[action]);conn.flush()
        deadline=time.monotonic()+1.35
        while time.monotonic()<deadline:
            raw=conn.read_until(b"\n",size=256).strip()
            if raw.startswith(PREFIX):
                line=raw[len(PREFIX):].decode("ascii",errors="replace")
                if line in ("ON","OFF","BUSY"):return line
        raise OSError("短時間で本体からテスト操作の応答がありません")

def render(token,status):
    return PAGE.replace("TOKEN",escape(token,quote=True)).replace("STATUS",escape(status)).encode("utf-8")

class TestServer(ThreadingHTTPServer):
    daemon_threads=True
    def __init__(self,port,backend):
        self.token=secrets.token_urlsafe(32)
        self.backend=backend
        super().__init__(("127.0.0.1",port),Handler)
        self.host=f"127.0.0.1:{self.server_port}"

class Handler(BaseHTTPRequestHandler):
    def log_message(self,*_args): pass
    def send_page(self,status="まだ操作していません。",code=200):
        b=render(self.server.token,status)
        self.send_response(code)
        for k,v in {"Content-Type":"text/html; charset=utf-8","Content-Length":str(len(b)),
          "Cache-Control":"no-store","X-Content-Type-Options":"nosniff","X-Frame-Options":"DENY",
          "Content-Security-Policy":"default-src 'none'; style-src 'unsafe-inline'; form-action 'self'; frame-ancestors 'none'"}.items():self.send_header(k,v)
        self.end_headers(); self.wfile.write(b)
    def allowed(self):
        return self.client_address[0]=="127.0.0.1" and self.headers.get("Host")==self.server.host
    def do_GET(self):
        if not self.allowed():return self.send_error(403)
        if self.path!="/":return self.send_error(404)
        self.send_page()
    def do_POST(self):
        if not self.allowed() or self.headers.get("Origin")!="http://"+self.server.host:return self.send_error(403)
        if self.path!="/control":return self.send_error(404)
        if self.headers.get("Transfer-Encoding") or self.headers.get_content_type()!="application/x-www-form-urlencoded":
            return self.send_error(400)
        lens=self.headers.get_all("Content-Length")
        if not lens or len(lens)!=1 or not lens[0].isascii() or not lens[0].isdigit() or not 1<=int(lens[0])<=400:
            return self.send_error(400)
        self.connection.settimeout(3)
        try:
            fields=parse_qs(self.rfile.read(int(lens[0])).decode("ascii"),strict_parsing=True,max_num_fields=2)
        except (ValueError,OSError):
            return self.send_error(400)
        token=fields.get("token",[])
        if len(token)!=1 or not token[0].isascii() or not secrets.compare_digest(token[0],self.server.token):
            return self.send_error(403)
        which=fields.get("a",[])
        if set(fields)!={"a","token"} or len(which)!=1 or which[0] not in COMMANDS:
            return self.send_error(400)
        try: message=self.server.backend(which[0])
        except OSError as err: return self.send_page("操作できませんでした。 "+str(err),503)
        self.send_page({"ON":"テスト中です。最長25秒で停止します。","OFF":"USBマイクテストはオフです。","BUSY":"通常の会話中か準備中です。テストは開始していません。"}.get(message,message))

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--port",type=int,default=18767)
    p.add_argument("--serial-port",default=SERIAL_PORT)
    args=p.parse_args()
    with TestServer(args.port,SerialControl(args.serial_port)) as server:
        print("Dashboard http://"+server.host,flush=True)
        server.serve_forever()

if __name__=="__main__":main()

