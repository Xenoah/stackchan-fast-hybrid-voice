import http from "node:http";
import {performance} from "node:perf_hooks";
import {load} from "chibi-runtime/tts";

const start = performance.now();
const speaker = await load("chibi-tts");
const voice = "mio";
const maxBytes = 4096;
const limit = 180;

function pcmWav(audio, hz) {
  if (!Number.isInteger(hz) || hz !== 24000 || !audio || !Number.isInteger(audio.length) ||
      audio.length < 1200 || audio.length > hz*50) throw new Error("invalid waveform");
  const b = Buffer.alloc(44 + audio.length*2);
  b.write("RIFF",0); b.writeUInt32LE(b.length-8,4); b.write("WAVEfmt ",8);
  b.writeUInt32LE(16,16);b.writeUInt16LE(1,20);b.writeUInt16LE(1,22);
  b.writeUInt32LE(hz,24);b.writeUInt32LE(hz*2,28);b.writeUInt16LE(2,32);
  b.writeUInt16LE(16,34);b.write("data",36);b.writeUInt32LE(b.length-44,40);
  let peak=0;
  for(let i=0;i<audio.length;i++){
    const x=audio[i];
    if(!Number.isFinite(x))throw new Error("non-finite waveform");
    const v=audio instanceof Int16Array ? x : Math.round(Math.max(-1, Math.min(1,x))*32767);
    peak=Math.max(peak,Math.abs(v));b.writeInt16LE(v,44+i*2);
  }
  if(peak<128)throw new Error("silent waveform");
  return b;
}
const warm = speaker.speak("\u304a\u306f\u3088\u3046\u3002",{voice});
pcmWav(warm.audio,warm.sampleRate);
console.log("chibi ready",Math.round(performance.now()-start),"ms",voice,warm.sampleRate);

function reply(res, code, body="", type="text/plain; charset=utf-8",headers={}){
  res.writeHead(code,{"Content-Type":type,"Content-Length":Buffer.byteLength(body),
    "Cache-Control":"no-store","X-Content-Type-Options":"nosniff",...headers});
  res.end(body);
}
const server=http.createServer({requestTimeout:5000,headersTimeout:5000,maxHeaderSize:8192},async (req,res)=>{
  if (req.socket.remoteAddress!=="127.0.0.1" || req.headers.host!=="127.0.0.1:50024" ||
      req.headers.origin) return reply(res,403);
  if (req.method==="GET"&&req.url==="/health") return reply(res,200,"chibi-ready");
  if (req.method!=="POST"||req.url!=="/speak") return reply(res,404);
  const len=Number(req.headers["content-length"]);
  if (req.headers["transfer-encoding"]||req.headers["content-type"]!=="application/json"||
      !Number.isInteger(len)||len<1||len>maxBytes) return reply(res,400);
  let body;
  try{
    const chunks=[];let n=0;
    for await(const chunk of req){n+=chunk.length;if(n>len)throw new Error();chunks.push(chunk);}
    if(n!==len)throw new Error();
    body=JSON.parse(new TextDecoder("utf-8",{fatal:true}).decode(Buffer.concat(chunks)));
  }catch{return reply(res,400);}
  const text=typeof body?.text==="string"?body.text.trim():"";
  if (!text||Array.from(text).length>limit||/[\u0000-\u001f\u007f]/u.test(text))return reply(res,400);
  try{
    const t=performance.now();
    const {audio,sampleRate}=speaker.speak(text,{voice});
    const b=pcmWav(audio,sampleRate);
    reply(res,200,b,"audio/wav",{"X-TTS-Ms":String(Math.round(performance.now()-t))});
  }catch{return reply(res,502);}
});
server.listen(50024,"127.0.0.1");
