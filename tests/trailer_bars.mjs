import {spawnSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import assert from 'node:assert/strict';
const ref=await import(pathToFileURL(process.argv[2]));
const inputs=[], expected=[];
for(const top of [...Array(27).keys(),120])
for(const bottom of [0,top,top+1,24,60])
for(const dots of [0,1,2])
for(const gray of [16,40,41]) {
  const frame=new Uint8Array(120*256).fill(gray);
  for(let y=0;y<120;y++)
    frame.fill(150,y*256,y*256+(y>=top && y<120-bottom ? 256 : dots*4));
  const bar=ref.detectLetterboxBar(frame,64,120);
  inputs.push([top,bottom,dots,gray].join(' '));
  expected.push([bar??-1,ref.letterboxZoomFromBars([bar,.11,.2])]);
}
const p=spawnSync(process.argv[3],[],{input:inputs.join('\n')+'\n',encoding:'utf8'});
assert.equal(p.status,0,p.stderr);
const actual=p.stdout.trim().split('\n').map(line=>line.split(' ').map(Number));
assert.deepEqual(actual,expected);
console.log(expected.length,'frames and zoom results matched');
