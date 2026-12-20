import http.client, threading, urllib.parse
from stackchan_test_panel import TestServer
actions=[]
def mock(a):
 actions.append(a)
 return {"on":"ON","off":"OFF","status":"OFF"}[a]
with TestServer(0,mock) as server:
 thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
 def req(method,path,headers=None,body=None):
  c=http.client.HTTPConnection("127.0.0.1",server.server_port,timeout=3)
  try:
   c.request(method,path,body,headers or {});r=c.getresponse();return r.status,r.read()
  finally:c.close()
 def form(a,origin=None,token=None):
  return req("POST","/control",{"Origin":origin or "http://"+server.host,"Content-Type":"application/x-www-form-urlencoded"},urllib.parse.urlencode({"token":token or server.token,"a":a}))
 try:
  assert req("GET","/")[0]==200
  assert req("GET","/",{"Host":"example.net"})[0]==403
  assert form("on",origin="http://example.net")[0]==403 and actions==[]
  assert form("on",token="incorrect")[0]==403 and actions==[]
  assert form("status")[0]==200
  assert form("on")[0]==200
  assert form("off")[0]==200
  assert form("bad")[0]==400 and actions==["status","on","off"]
  print("PASS rendered page, same-origin and token enforcement, read-only GET, status/start/stop callbacks")
 finally:server.shutdown()

