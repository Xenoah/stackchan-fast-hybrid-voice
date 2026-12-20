"""StackChan Fast Hybrid Voice: version 3 relay, local IP allowlist retained."""
from __future__ import annotations
import concurrent.futures as cf
import http.client
import argparse
import ipaddress
import re
import secrets
import sys
import threading
import time
from urllib.parse import parse_qs, urlencode, urlsplit
from http.server import ThreadingHTTPServer

import stackchan_fast as prev
WORK=cf.ThreadPoolExecutor(max_workers=1,thread_name_prefix="muse")
JOBS={}
LOCK=threading.Lock()
CACHED_QUERY={}
CACHED_WAV={}
FILLERS={"A":"えっとね。","B":"うーん。","C":"ちょっと考えるね。"}
FAILURE="ごめん、うまく返せなかった。もう一度話してね。"

def choose_filler(text):
    prompt=("Pick a short Japanese acknowledgment, not an answer. Choose one letter. "
            "A general question, B pondering, C complicated question.\n"
            "Utterance: "+text+"\nLetter:")
    try:
        d=prev.muse.request("127.0.0.1",23866,"/completion",
             {"prompt":prompt,"temperature":0,"n_predict":2,
              "grammar":'root ::= "A" | "B" | "C"',"stop":["\n"],"cache_prompt":True},timeout=1.2)
        if (pick:=d.get("content","").strip()) in FILLERS:
            print("fast ack generated",flush=True)
            return FILLERS[pick]
    except (OSError,ValueError,TypeError,AttributeError,http.client.HTTPException):
        pass
    return FILLERS["B"]

def usable_answer(d):
    if d.get("truncated"): return None
    raw = (d.get("content") or "").strip()
    # Only extract the spoken final channel, never a reasoning segment.
    markers = ("<|start|>assistant to=user<|message|>",
               "<|channel|>final<|message|>")
    for marker in markers:
        if marker in raw:
            raw = raw.rsplit(marker,1)[1].split("<|",1)[0].strip()
            break
    else:
        if "<|" in raw or re.search(r"(?i)</?think|\banalysis\b",raw):
            return None
    first=next((ln.strip() for ln in raw.splitlines() if ln.strip()),"")
    first=re.sub(r"^(?:ロボ|スタックチャン|回答)[:：]\s*","",first).strip("「」\"")
    end=re.search(r"[。！？!?]",first)
    if end: first=first[:end.end()]
    elif d.get("stop_type")=="limit": return None
    if not 2<=len(first)<=90 or not re.search(r"[ぁ-ヿ一-龯]",first) or re.search(r"[\x00-\x1f<>]",first):
        return None
    return first

# Use the same Muse for the answer. The small Qwen model remains an acknowledgement only.
_SPEED_QUERY=re.compile(r"[?\uff1f]|(?:\u4f55\u8272|\u4f55\u770c|\u4f55\u6642|\u4f55\u3067\u3059\u304b|\u4f55\u3060\u3063\u3051|\u306a\u305c|\u306a\u3093\u3067|\u3069\u3046\u3057\u3066|\u3069\u306e|\u3069\u308c|\u3044\u304f\u3064|\u6559\u3048\u3066|\u8db3\u3059\u3068|\u304b\u3051\u308b\u3068|\u3067\u3059\u304b|\u307e\u3059\u304b)")
_SPEED_STOPS=("\u3002","\uff01","\uff1f")

def short_muse_draft(text, history):
    clean=lambda s: re.sub(r"[<>\r\n]+"," ",s).strip()
    past="".join(f"\u4eba: {clean(q)}\n\u30ed\u30dc: {clean(a)}\n" for q,a in history[-3:])
    prompt=("\u5c0f\u3055\u306a\u30ed\u30dc\u30c3\u30c8\u3002\u6700\u5f8c\u306e\u767a\u8a00\u3060\u3051\u306b\u3001\u89aa\u3057\u3044\u65e5\u672c\u8a9e\u3067\u7c21\u6f54\u306b\u4e00\u6587\u3067\u7b54\u3048\u308b\u3002\u76f8\u3065\u3061\u30fb\u601d\u8003\u904e\u7a0b\u306f\u4e0d\u8981\u3002\n"+past+f"\u4eba: {clean(text)}\n\u30ed\u30dc: ")
    d=prev.muse.request("127.0.0.1",23865,"/completion",
        {"prompt":prompt,"temperature":0.3,"seed":73,"n_predict":40,
         "stop":[*_SPEED_STOPS,"\n\u4eba:","<|return|>","<|end|>"],"cache_prompt":True},timeout=9)
    raw=(d.get("content") or "").strip()
    word=d.get("stopping_word","")
    if word in _SPEED_STOPS and not raw.endswith(_SPEED_STOPS):
        d=dict(d,content=raw+word)
    a=usable_answer(d)
    if not a and re.fullmatch(r"[+-]?[0-9]+(?:\.[0-9]+)?",raw) and not d.get("truncated"):
        a=raw+"\u3060\u3088\u3002"
    if a and re.sub(r'\W+','',a).casefold()!=re.sub(r'\W+','',text).casefold() and not re.search(r"\u65e5\u672c\u8a9e\u3067|\u77ed\u3044\u4e00\u6587|\u30b9\u30bf\u30c3\u30af\u30c1\u30e3\u30f3[:\uff1a]",a):
        return a
    return None

def muse_job(text,key):
    t=time.monotonic()
    history=prev.HISTORY.get(key,(0,[]))
    if t-history[0]>900: history=(t,[])
    if len(text)<=100 and _SPEED_QUERY.search(text):
        try:
            a=short_muse_draft(text,history[1])
            if a:
                if key not in prev.HISTORY and len(prev.HISTORY)>=8:
                    prev.HISTORY.pop(min(prev.HISTORY,key=lambda k:prev.HISTORY[k][0]))
                prev.HISTORY[key]=(time.monotonic(),(history[1]+[(text,a)])[-3:])
                print("muse done",round(time.monotonic()-t,2),flush=True)
                print("muse short accepted",flush=True)
                return a
        except (OSError,ValueError,KeyError,TypeError,IndexError,AttributeError,http.client.HTTPException):
            pass
    turns="".join(f"人: {q}\nロボ: {a}\n" for q,a in history[1])
    basics=("You are a tiny Japanese desk robot called StackChan. "
            "Write one concise, natural Japanese sentence as the robot. No reasoning text or stage notes.\n"
            "人: おはよう。\nロボ: おはよう！\n"
            "人: 好きな食べ物はラーメンだよ。\nロボ: ラーメンが好きなんだね。\n")
    def draft(context,timeout):
        q=basics+context+f"人: {text}\nロボ: "
        d=prev.muse.request("127.0.0.1",23865,"/completion",
            {"prompt":q,"temperature":0.3,"seed":73,"n_predict":72,
             "stop":["\n人:","<|return|>","<|end|>"],"cache_prompt":True},timeout=timeout)
        return usable_answer(d)
    for context,timeout in ((turns,18),("",11)):
        try:
            a=draft(context,timeout)
            if a:
                if key not in prev.HISTORY and len(prev.HISTORY)>=8:
                    prev.HISTORY.pop(min(prev.HISTORY,key=lambda k:prev.HISTORY[k][0]))
                prev.HISTORY[key]=(time.monotonic(),(history[1]+[(text,a)])[-3:])
                print("muse done",round(time.monotonic()-t,2),flush=True)
                return a
        except (OSError,ValueError,KeyError,TypeError,IndexError,AttributeError,http.client.HTTPException):
            pass
    print("muse fallback",flush=True)
    return FAILURE

def expire(now):
    for k,(_,future,stamp) in list(JOBS.items()):
        if future.done() and now-stamp>=65: JOBS.pop(k,None)

def warm():
    for text in FILLERS.values():
        c=http.client.HTTPConnection("127.0.0.1",50021,timeout=7)
        try:
            c.request("POST","/audio_query?"+urlencode({"text":text,"speaker":3}))
            r=c.getresponse(); body=r.read(65537)
            if r.status!=200 or not 1<=len(body)<=65536: continue
            c.request("POST","/synthesis?speaker=3",body,{"Content-Type":"application/json"})
            r=c.getresponse(); wav=r.read(1048577)
            if r.status==200 and 44<len(wav)<=1048576 and wav[:4]==b"RIFF":
                CACHED_WAV[body]=wav
                CACHED_QUERY[text]=body
        except (OSError,http.client.HTTPException):
            return
        finally:
            c.close()
    print("fast audio cache",len(CACHED_QUERY),flush=True)

class Handler(prev.Handler):
    def do_GET(self):
        if self.path=="/health": return super().do_GET()
        if self.client_address[0]!=self.server.robot: return self.say(403)
        match=re.fullmatch(r"/turn/([0-9a-f]{16})",self.path)
        key=self.headers.get("X-Conversation","")
        if not match or not re.fullmatch(r"[0-9a-f]{16}",key): return self.say(404)
        with LOCK:
            expire(time.monotonic())
            entry=JOBS.get(match[1])
        if not entry or entry[0]!=key: return self.say(404)
        future=entry[1]
        if not future.done(): return self.say(204)
        return self.say(200,future.result().encode(),"text/plain; charset=utf-8")

    def do_POST(self):
        if self.client_address[0]!=self.server.robot: return self.say(403)
        route=urlsplit(self.path)
        if not self.headers.get("Transfer-Encoding") and not route.netloc and not route.scheme and not route.fragment:
            if route.path=="/audio_query" and self.headers.get_all("Content-Length") in (None,["0"]):
                q=parse_qs(route.query,max_num_fields=8) if route.query.count("&")<8 else {}
                if q.get("speaker")==["3"] and len(q.get("text",[]))==1 and q["text"][0] in CACHED_QUERY:
                    return self.say(200,CACHED_QUERY[q["text"][0]],"application/json")
            if route.path=="/synthesis" and route.query=="speaker=3" and CACHED_WAV:
                try:
                    sizes=self.headers.get_all("Content-Length")
                    if not sizes or len(sizes)!=1 or not 1<=int(sizes[0])<=65536: return self.say(400)
                    n=int(sizes[0]); body=self.rfile.read(n)
                    if len(body)!=n: return self.say(400)
                    if body in CACHED_WAV:
                        print("/synthesis 200 cached",flush=True)
                        return self.say(200,CACHED_WAV[body],"audio/wav")
                    c=http.client.HTTPConnection("127.0.0.1",50021,timeout=12)
                    try:
                        c.request("POST","/synthesis?speaker=3",body,{"Content-Type":"application/json"})
                        r=c.getresponse(); b=r.read(4*1024*1024+1)
                        if len(b)>4*1024*1024: return self.say(502)
                        print("/synthesis",r.status,len(b),flush=True)
                        return self.say(r.status,b,"audio/wav" if r.status==200 else "application/json")
                    finally: c.close()
                except (OSError,ValueError,http.client.HTTPException):
                    return self.say(502)
        if self.path!="/hear" or self.headers.get("X-Voice-Protocol")!="3":
            return super().do_POST()
        key=self.headers.get("X-Conversation","")
        if (not re.fullmatch(r"[0-9a-f]{16}",key) or self.headers.get("Transfer-Encoding")
            or self.headers.get_all("Content-Length")!=[str(prev.N)]
            or self.headers.get("Content-Type")!="application/octet-stream"):
            return self.say(400)
        if not prev.LOCK.acquire(blocking=False): return self.say(409)
        try:
            raw=self.rfile.read(prev.N)
            if len(raw)!=prev.N: return self.say(400)
            t=time.monotonic()
            heard=prev.transcribe(raw)
            heard=re.sub(r"\s*[\(\[（【](?:音楽|無音|雑音|ノイズ|拍手)[\)\]）】]\s*"," ",heard).strip()
            if not heard:
                print("asr no speech",flush=True)
                return self.say(204)
            print("asr ok",len(heard),round(time.monotonic()-t,2),flush=True)
            with LOCK:
                expire(t)
                if any(not entry[1].done() for entry in JOBS.values()): return self.say(409)
                if prev.quick_reply(heard) is not None:
                    short=True
                else:
                    short=False
                    if len(JOBS)>=8: JOBS.pop(min(JOBS,key=lambda k:JOBS[k][2]))
                    token=secrets.token_hex(8)
                    job=WORK.submit(muse_job,heard,key)
                    JOBS[token]=(key,job,time.monotonic())
            if short:
                return self.say(200,prev.exchange(heard,key).encode(),"text/plain; charset=utf-8")
            filler=choose_filler(heard)
            if job.done():
                return self.say(200,job.result().encode(),"text/plain; charset=utf-8")
            print("fast ack sent",round(time.monotonic()-t,2),flush=True)
            return self.say(202,(token+"\n"+filler).encode(),"text/plain; charset=utf-8")
        except (OSError,ValueError,KeyError,TypeError,RuntimeError,http.client.HTTPException):
            print("voice error",flush=True)
            return self.say(502)
        finally:
            prev.LOCK.release()

def lan_address(value):
    address=ipaddress.IPv4Address(value)
    if not any(address in ipaddress.IPv4Network(net)
                for net in ("10.0.0.0/8","172.16.0.0/12","192.168.0.0/16")):
        raise argparse.ArgumentTypeError("RFC1918 private LAN IPv4 required")
    return str(address)

def main():
    parser=argparse.ArgumentParser(description="StackChan Fast Hybrid Voice local relay")
    parser.add_argument("--listen-host",required=True,type=lan_address)
    parser.add_argument("--device-ip",required=True,type=lan_address)
    parser.add_argument("--port",type=int,default=50022)
    parser.add_argument("--chibi-tts",action="store_true",help="Use local chibi TTS with VOICEVOX fallback")
    a=parser.parse_args()
    if a.listen_host==a.device_ip or not 1024<=a.port<=65535:
        parser.error("Different LAN addresses and a port between 1024 and 65535 are required")
    handler=Handler
    if a.chibi_tts:
        from stackchan_chibi import install
        handler=install(Handler,lambda _text: None,CACHED_WAV)
    with ThreadingHTTPServer((a.listen_host,a.port),handler) as srv:
        srv.robot=a.device_ip
        threading.Thread(target=warm,name="filler-audio",daemon=True).start()
        print("Relay ready: StackChan Fast Hybrid Voice",flush=True)
        srv.serve_forever()

if __name__=="__main__":
    sys.dont_write_bytecode=True
    main()

