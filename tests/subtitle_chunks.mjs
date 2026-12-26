import {spawnSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import assert from 'node:assert/strict';
const {computeOpenSubtitlesHash}=await import(pathToFileURL(process.argv[2]));
const input=[],expected=[];
for(const size of [65546,131071,131072,131073,200000,300007,1048576])
for(const seed of [0,7,123,255]) {
  input.push(size+' '+seed);
  globalThis.fetch=async(url,options)=>{
    if(options.method==='HEAD')return new Response(null,{headers:{'Content-Length':String(size)}});
    const start=Number(/^bytes=(\d+)-/.exec(options.headers.Range||options.headers.range)[1]);
    const bytes=Uint8Array.from({length:65536},(_,i)=>((i+start)*31+seed)&255);
    return new Response(bytes,{status:206,headers:{'Content-Range':'bytes '+start+'-'+(start+65535)+'/'+size}});
  };
  const r=await computeOpenSubtitlesHash('https://files.example/movie');
  expected.push(r?.hash??'none');
}
const child=spawnSync(process.argv[3],[],{input:input.join('\n')+'\n',encoding:'utf8'});
assert.equal(child.status,0,child.stderr);
assert.deepEqual(child.stdout.trim().split('\n'),expected);
console.log(expected.length,'subtitle file comparisons matched');
