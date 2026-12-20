import http.client
import pathlib
import sys
import threading
import unittest
from unittest.mock import patch
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"gateway"))
import stackchan_hybrid as h

ID="0123456789abcdef"

class HybridTest(unittest.TestCase):
    def setUp(self):
        self.s=h.ThreadingHTTPServer(("127.0.0.1",0),h.Handler)
        self.s.robot="127.0.0.1"
        self.thread=threading.Thread(target=self.s.serve_forever,daemon=True)
        self.thread.start()
        self.addCleanup(self.s.server_close)
        self.addCleanup(self.s.shutdown)

    def query(self, method,path,data=None,key=ID,**args):
        headers={"X-Conversation":key,"X-Voice-Protocol":"3"}
        if data is not None: headers["Content-Type"]="application/octet-stream"
        headers.update(args)
        e=http.client.HTTPConnection("127.0.0.1",self.s.server_port,timeout=3)
        try:
            e.request(method,path,data,headers)
            response=e.getresponse()
            return response.status,response.read()
        finally: e.close()

    def test_peer_and_utterance_validation(self):
        self.s.robot="192.168.50.2"
        self.assertEqual(self.query("POST","/hear",b"x")[0],403)
        self.s.robot="127.0.0.1"
        self.assertEqual(self.query("POST","/hear",b"x")[0],400)
        self.assertEqual(self.query("POST","/hear",bytes(h.prev.N),key="bad")[0],400)

    def test_exact_quick_routing(self):
        self.assertIsNotNone(h.prev.quick_reply("おはよう。"))
        self.assertIsNone(h.prev.quick_reply("おはようって何語？"))
        self.assertIsNone(h.prev.quick_reply("さっきおはようって言った？"))

    def test_final_only(self):
        self.assertIsNone(h.usable_answer({"content":"<|channel|>analysis<|message|>internal text"}))
        self.assertEqual(h.usable_answer({"content":"<|channel|>analysis<|message|>internal<|channel|>final<|message|>青でしたね。"}),"青でしたね。")

    def test_filler_then_muse(self):
        started=threading.Event(); release=threading.Event()
        def deliberate(*args):
            started.set(); release.wait(2); return "青でしたね。"
        self.addCleanup(release.set)
        with patch.object(h.prev,"transcribe",return_value="好きな色は青です。"), \
             patch.object(h,"muse_job",side_effect=deliberate), \
             patch.object(h,"choose_filler",return_value="えっとね。"):
            code,body=self.query("POST","/hear",bytes(h.prev.N))
            self.assertEqual(code,202)
            self.assertTrue(started.wait(0.5))
            key,phrase=body.decode().split("\n",1)
            self.assertEqual(phrase,"えっとね。")
            self.assertEqual(self.query("GET","/turn/"+key,key="f"*16)[0],404)
            self.assertEqual(self.query("GET","/turn/"+key)[0],204)
            release.set()
            h.JOBS[key][1].result(2)
            self.assertEqual(self.query("GET","/turn/"+key),(200,"青でしたね。".encode()))
            with h.LOCK: h.JOBS.clear()

if __name__=="__main__": unittest.main()

