"""Local chibi-tts adapter for the existing StackChan VOICEVOX-shaped LAN route."""
import http.client
import json
import re
import time
from urllib.parse import parse_qs, urlencode, urlsplit

_CAP=4*1024*1024
_TAG="stackchan-chibi-v1"
_SPEAKER=3

def _valid(text):
    return isinstance(text,str) and 0<len(text.strip())<=180 and not re.search(r"[\x00-\x1f\x7f]",text) and not text.startswith("__")

def _post(port,url,body=None,headers=None,timeout=3,cap=_CAP):
    c=http.client.HTTPConnection("127.0.0.1",port,timeout=timeout)
    try:
        c.request("POST",url,body,headers or {})
        r=c.getresponse()
        b=r.read(cap+1)
        if not 0<len(b)<=cap:
            raise ValueError("invalid response length")
        return r.status,b
    finally:
        c.close()

def _wav(b):
    return len(b)>44 and b[:4]==b"RIFF" and b[8:12]==b"WAVE"

def chibi_wav(text):
    if not _valid(text):raise ValueError("invalid text")
    body=json.dumps({"text":text},ensure_ascii=False).encode("utf-8")
    code,b=_post(50024,"/speak",body,{"Content-Type":"application/json"},timeout=2)
    if code!=200 or not _wav(b):raise ValueError("chibi response not a WAV")
    return b

def fallback_wav(text):
    q="/audio_query?"+urlencode({"speaker":_SPEAKER,"text":text})
    code,body=_post(50021,q,timeout=5,cap=65536)
    if code!=200: raise ValueError("VOICEVOX query failed")
    return fallback_synthesis(body)

def fallback_synthesis(body):
    code,b=_post(50021,"/synthesis?speaker=3",body,{"Content-Type":"application/json"},timeout=12)
    if code!=200 or not _wav(b):raise ValueError("VOICEVOX response not a WAV")
    return b

def install(base,note_spoken,cached_wav):
    class Handler(base):
        def do_POST(self):
            if self.client_address[0]!=self.server.robot or self.headers.get("Transfer-Encoding"):
                return super().do_POST()
            u=urlsplit(self.path)
            if u.scheme or u.netloc or u.fragment:
                return super().do_POST()
            if u.path=="/audio_query" and len(u.query)<=4096 and u.query.count("&")<8:
                if self.headers.get_all("Content-Length") in (None,["0"]):
                    q=parse_qs(u.query,max_num_fields=8)
                    t=q.get("text",[])
                    if q.get("speaker")==[str(_SPEAKER)] and len(t)==1 and _valid(t[0]):
                        note_spoken(t[0])
                        b=json.dumps({"engine":_TAG,"text":t[0]},ensure_ascii=False).encode("utf-8")
                        return self.say(200,b,"application/json")
            if u.path!="/synthesis" or u.query!="speaker=3":
                return super().do_POST()
            lengths=self.headers.get_all("Content-Length")
            if not lengths or len(lengths)!=1 or re.fullmatch(r"[0-9]{1,5}",lengths[0]) is None:
                return self.say(400)
            n=int(lengths[0])
            if not 1<=n<=65536:return self.say(400)
            try:
                body=self.rfile.read(n)
                if len(body)!=n:return self.say(400)
                try: j=json.loads(body)
                except (ValueError,UnicodeError): j=None
                if isinstance(j,dict) and j.get("engine")==_TAG:
                    t=j.get("text")
                    if set(j)!={"engine","text"} or not _valid(t):return self.say(400)
                    then=time.monotonic()
                    try:
                        b=chibi_wav(t)
                        print("tts chibi ms",round((time.monotonic()-then)*1000),flush=True)
                    except (OSError,ValueError,http.client.HTTPException):
                        b=fallback_wav(t)
                        print("tts voicevox fallback",flush=True)
                    return self.say(200,b,"audio/wav")
                b=cached_wav.get(body)
                if b is None:b=fallback_synthesis(body)
                return self.say(200,b,"audio/wav")
            except (OSError,ValueError,http.client.HTTPException):
                return self.say(502)
    return Handler
