"""Loopback inference/TTS and scoped relay primitives. No audio or text persistence."""
import http.client
import json
import re
from http.server import BaseHTTPRequestHandler
from urllib.parse import urlsplit

def request(host,port,path,obj,timeout=10):
    if host!="127.0.0.1": raise ValueError("loopback service required")
    c=http.client.HTTPConnection(host,port,timeout=timeout)
    try:
        c.request("POST",path,json.dumps(obj,ensure_ascii=False).encode(),{"Content-Type":"application/json"})
        r=c.getresponse(); raw=r.read(65537)
        if r.status!=200 or len(raw)>65536: raise ValueError("local inference response invalid")
        d=json.loads(raw)
        if not isinstance(d,dict): raise ValueError("JSON object expected")
        return d
    finally: c.close()

def text_for(q):
    prompt="Answer as a tiny Japanese desk robot. Use one short Japanese sentence and no stage directions.\n人: おはよう。\nロボ: おはよう！\n人: "+q+"\nロボ: "
    d=request("127.0.0.1",23865,"/completion",{"prompt":prompt,"temperature":0.25,"seed":73,
        "n_predict":45,"stop":["\n","<|start|>"],"cache_prompt":True},timeout=18)
    t=(d.get("content") or "").strip()
    if not 2<=len(t)<=90 or not re.search(r"[ぁ-ヿ一-龯]",t) or re.search(r"[\x00-\x1f<>]",t):
        raise ValueError("invalid short answer")
    return t

class Relay(BaseHTTPRequestHandler):
    def setup(self):
        super().setup(); self.connection.settimeout(8)
    def log_message(self,*args): pass
    def say(self,status,body=b"",typ="text/plain"):
        self.send_response(status)
        self.send_header("Content-Type",typ)
        self.send_header("Content-Length",str(len(body)))
        self.send_header("Connection","close")
        self.end_headers()
        if body: self.wfile.write(body)
    def do_GET(self):
        if self.path=="/health" and self.client_address[0] in (self.server.server_address[0],self.server.robot):
            return self.say(200,b"ok")
        return self.say(403)
    def do_POST(self):
        if self.client_address[0]!=self.server.robot: return self.say(403)
        u=urlsplit(self.path)
        if u.scheme or u.netloc or u.fragment or u.path not in ("/audio_query","/synthesis") or not re.fullmatch(r"[A-Za-z0-9%=+&_.,~\-]{0,4096}",u.query):
            return self.say(404)
        c=http.client.HTTPConnection("127.0.0.1",50021,timeout=12)
        try:
            sizes=self.headers.get_all("Content-Length",["0"])
            if self.headers.get("Transfer-Encoding") or len(sizes)!=1: return self.say(400)
            n=int(sizes[0])
            if not 0<=n<=65536: return self.say(413)
            data=self.rfile.read(n)
            if len(data)!=n: return self.say(400)
            c.request("POST",self.path,data,{"Content-Type":"application/json"})
            r=c.getresponse(); b=r.read(4*1024*1024+1)
            if len(b)>4*1024*1024: return self.say(502)
            print(u.path,r.status,len(b),flush=True)
            return self.say(r.status,b,"audio/wav" if u.path=="/synthesis" and r.status==200 else "application/json")
        except (OSError,ValueError,http.client.HTTPException):
            return self.say(502)
        finally: c.close()

