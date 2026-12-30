import http from 'node:http';
import {readFile} from 'node:fs/promises';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {spawn} from 'node:child_process';
const root=path.dirname(fileURLToPath(import.meta.url)),project=path.resolve(root,'../UnrealDock.uproject');
let frame=null,stamp=0,seq=0,unreal=null;
const server=http.createServer(async(req,res)=>{
 const url=new URL(req.url,'http://127.0.0.1:8765');
 if(req.headers.origin&&!['http://127.0.0.1:8765','http://localhost:8765'].includes(req.headers.origin)){res.writeHead(403);res.end();return;}
 res.setHeader('Cache-Control','no-store');res.setHeader('X-Content-Type-Options','nosniff');
 if(url.pathname==='/frame.jpg'&&req.method==='POST'){
  if(req.headers['content-type']!=='image/jpeg'){res.writeHead(415);res.end();return;}
  let count=0;const chunks=[];for await(const chunk of req){count+=chunk.length;if(count>524288){res.writeHead(413);res.end();return;}chunks.push(chunk);}const data=Buffer.concat(chunks);if(data[0]!==0xff||data[1]!==0xd8){res.writeHead(400);res.end();return;}frame=data;stamp=Date.now();seq++;res.writeHead(204);res.end();return;
 }
 if(url.pathname==='/frame.jpg'&&req.method==='GET'){if(!frame||Date.now()-stamp>700){res.writeHead(204);res.end();return;}res.writeHead(200,{'Content-Type':'image/jpeg','X-Frame-Sequence':String(seq),'X-Frame-Age-Ms':String(Date.now()-stamp)});res.end(frame);return;}
 if(url.pathname==='/status'){res.writeHead(200,{'Content-Type':'application/json'});res.end(JSON.stringify({live:Date.now()-stamp<700,frames:seq,unrealRunning:!!unreal}));return;}
 if(url.pathname==='/launch'&&req.method==='POST'){
  if(!unreal){unreal=spawn(path.join(process.env.UE_ROOT || '/Users/Shared/Epic Games/UE_5.8','Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor'),[project,'/Engine/Maps/Entry?game=/Script/UnrealDock.DockGameMode','-game','-windowed','-ResX=1440','-ResY=900','-NoSplash','-log'],{stdio:'ignore'});unreal.on('exit',()=>{unreal=null;});unreal.on('error',()=>{unreal=null;});}
  res.writeHead(200,{'Content-Type':'application/json'});res.end(JSON.stringify({launched:true}));return;
 }
 try{const name=url.pathname==='/'?'index.html':url.pathname.slice(1);if(!['index.html','bridge.js'].includes(name))throw Error();const data=await readFile(path.join(root,name));res.writeHead(200,{'Content-Type':name.endsWith('.js')?'text/javascript':'text/html'});res.end(data);}catch{res.writeHead(404);res.end('Not found');}
});server.listen(8765,'127.0.0.1',()=>console.log('Desk View → Unreal bridge: http://127.0.0.1:8765'));
