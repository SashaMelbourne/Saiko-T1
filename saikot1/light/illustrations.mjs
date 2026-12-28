// Light materials for the original 128 unit construction drawings.
// The three folder layers, the paper fold and all pictograms remain independent.
import {execFileSync} from 'node:child_process'
import {join} from 'node:path'
const source=join(process.argv[2],'models.mjs')
const scene=(...flags)=>JSON.parse(execFileSync(process.execPath,[source,...flags],{maxBuffer:8<<20}))
const original=scene(), opt=scene('--optical'), out=scene('--daylight')
const milk='ffffff e5e5e5', saikot1='fcfcfc d7d7d7', coverStock='f9f9f9 cfcfcf', tabStock='cacaca 949494'
const frost='fdfdfd dadada', nickel='c3c3c3 898989', silver='dedede a2a2a2'
const graphite='505050 2c2c2c', ash='787878 484848', grey='9e9e9e 6a6a6a'
const jade='38a79c 05635f', deep='267f79 064c4b', amber='eda854 ac5b1d', gold='fac76b b8772e'
const screen='5e5e5e 282828', key='717171 3a3a3a', black='353535 151515', white='ffffff f3f3f3'
const shape=(svg,color,b=1.6,z=1,power=.72,shadow=.24)=>{
 const [a,c=a]=color.split(' ')
 return {svg,a,c,b,z,power,shadow}
}
const rect=(x,y,w,h,r=0)=>'<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+r+'"/>'
const circle=(x,y,r)=>'<circle cx="'+x+'" cy="'+y+'" r="'+r+'"/>'
const line=(d,w)=>'<path d="'+d+'" stroke="black" stroke-width="'+w+'" stroke-linecap="round" stroke-linejoin="round" fill="none"/>'
const path=d=>'<path fill-rule="evenodd" d="'+d+'"/>'
const tr=(s,t)=>'<g transform="'+t+'">'+s+'</g>'
const repeat=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('')
const slab=(svg,color=saikot1)=>shape(svg,color,3.55,1.9,.76,.26)
const detail=(svg,color=graphite)=>shape(svg,color,1.12,.84,.68,.23)
const inset=(svg,color=graphite)=>shape(svg,color,-1.2,0,.62,0)
const copy=(id,tones,src=original[id])=>{
 if(!src || src.length!==tones.length)throw Error('Check layers for '+id+' ('+src?.length+')')
 out[id]=src.map((v,i)=>{
   const tone=tones[i]
   if(tone===null)return v
   const first=i===0
   return shape(v.svg,tone,Math.sign(v.b)*Math.min(first?3.5:2.7,Math.abs(v.b)),Math.min(first?1.85:1.35,v.z),Math.min(.78,v.power),v.z?(v.shadow??.24):0)
 })
}
const labels='blue cyan red green violet orange pink grey yellow brown black magenta turquoise'.split(' ').map(n=>'folder-'+n)
for(const [id,layers] of Object.entries(original)){
 if(id==='folder'||id.startsWith('folder-')){
   const [tab,paper,face,badge]=layers
   const tag=labels.includes(id)
   const cover=tag?face.a+' '+face.c:id==='folder-open'?'eeeeee c9c9c9':coverStock
   const back=tag?tab.a+' '+tab.c:tabStock
   // The darker binding separates the pale surfaces at list-view sizes.
   const trim=shape(tr(face.svg,'translate(0 1.15)'),tag?back:'b5b5b5 878787',1.25,1.55,.50,.22)
   out[id]=[shape(tab.svg,back,2.4,1.3,.68,.22),
            shape(paper.svg,white,1.25,.78,.62,.20),trim,
            shape(face.svg,cover,2.62,1.4,.74,.24)]
   if(badge)out[id].push(detail(badge.svg,id==='folder-favorites'?'ba7436 864216':'606060 383838'))
   // The front pictogram needs a wider footprint on a 16px row. Keep its
   // centre fixed while making the tab and the single white sheet distinct.
   if(!tag){
     const [backLayer,sheet,base,coverLayer,mark]=out[id]
     out[id+'.small']=[{...backLayer,a:'b9b9b9',c:'777777'},sheet,base,
       {...coverLayer,a:id==='folder-open'?'e4e4e4':'efefef',c:'b9b9b9'}]
     if(mark)out[id+'.small'].push({...mark,svg:tr(mark.svg,'translate(64 78.5) scale(1.19) translate(-64 -78.5)')})
   }
 }else if(id.startsWith('applications-')){
   out[id]=[slab(layers[0].svg),detail(layers[1].svg,id==='applications-favorites'?amber:graphite)]
 }
}
copy('user-home',[saikot1,'a4a4a4 707070',ash,white])
copy('user-desktop',[grey,nickel,silver,screen,milk])
copy('computer',[grey,nickel,silver,screen])
copy('user-identity',[saikot1,graphite])
copy('user-trash',[ash,saikot1,grey,nickel])
copy('user-trash-full',[silver,white,saikot1,grey,nickel])
copy('input-gaming',['e1e1e2 b5b5b7',graphite,jade,ash,graphite,grey,ash])
const disk=[nickel,frost,silver,milk,ash,grey,graphite,jade]
copy('drive-harddisk',disk)
copy('drive-harddisk-solidstate',[nickel,saikot1,ash,gold])
copy('drive-removable-media',[silver,ash,saikot1,graphite])
copy('drive-optical',['f6f6f6 b9b9b9','dadada c4c4c4','f5f5f5 dcdcdc',grey])
copy('phone',[nickel,screen,black,milk])
copy('camera-photo',[nickel,grey,frost,'dcdcdc b0b0b0',ash,black,screen,black,milk,grey,nickel,jade])
copy('input-keyboard',[silver,milk,white])
copy('input-keyboard.small',[nickel,milk],opt['input-keyboard.small'])
const kdenlive=['ffffff e0e5eb','509cdd 2167af','518dd0 224f95','f56656 ce383f']
copy('kdenlive',kdenlive,opt['kdenlive.optical'])
copy('kdenlive.small',kdenlive,opt['kdenlive.small'])
copy('input-mouse',['e2e2e3 b3b3b5',grey,graphite,silver])
copy('printer',[white,silver,graphite,jade,milk,ash])
copy('media-flash',[saikot1,ash,milk])
copy('network-wired',[saikot1,graphite,gold])
copy('battery',[grey,saikot1,ash,jade,white])
// Paper has a quiet edge on white sidebars. Put the format colour into
// the print and a separate folded corner, keeping plain paper neutral.
const colors={
 'application-pdf':['e85949 b32d36','f7aaa0 d6665f'],
 'x-office-spreadsheet':['509c65 226641','a1d1a9 639e72'],
 'x-office-presentation':['ef9c49 b54d21','ffd493 e88f50'],
 'text-html':['e58739 b94919','ffc88a e38649'],
 'image-x-generic':['41a38c 176759','96d8c6 58a18e'],
 'video-x-generic':['8b7dcc 53459c','bdb5e9 8881be'],
 'audio-x-generic':['cf6485 9d315d','efa7bd cc6e90'],
 'application-json':['946b53 5a4032','d7b797 b28d74'],
 'application-x-font-ttf':['965fac 67417c','d0addb a879b8'],
 'text-css':['a261a7 703977','d6a4d3 a675af'],
 'application-x-appimage':['9b6dbd 674189','cbaadd 946eae'],
 'application-vnd.android.package-archive':['66a350 34713e','b6d59e 79a965'],
 'application-x-bittorrent':['509f6e 206440','a7d4b8 72a282'],
 'application-x-yaml':[jade,'94d1c8 549e99'],
 'application-epub+zip':[jade,'94d1c8 549e99'],
 'model-x-generic':[jade,'94d1c8 549e99']
}
const paper=original['text-plain'][0].svg
for(const [id,layers] of Object.entries(original)){
 if(layers[0].svg!==paper || out[id])continue
 const [ink,fold]=colors[id]??[graphite,silver]
 const face=id==='application-x-compressed-tar'?coverStock:id==='text-plain'||id==='kwrite'?milk:'fbfbfb dcdcdc'
 const deco={
   'application-x-compressed-tar':[ash,milk,silver,graphite],
   'application-x-python':['4e9fdb 2b628d','ffce57 e3982e'],
   'application-x-windows-executable':['55afe5 187ebd'],
 }[id]??[ink]
 if(deco.length!==layers.length-2)throw Error('Unknown document layers '+id)
 out[id]=[slab(paper,face),shape(layers[1].svg,fold,1.75,1.95,.68,.29),
   ...deco.map((tone,i)=>shape(layers[i+2].svg,tone,layers[i+2].b<0?-1.35:1.15,layers[i+2].b<0?0:1.03,.62,.22))]
 if(layers.length===3&&id!=='text-plain'&&id!=='text-x-preview'){
   const [sheet,corner,sign]=out[id]
   out[id+'.small']=[sheet,corner,{...sign,svg:tr(sign.svg,'translate(64 76) scale(1.13) translate(-64 -76)')}]
 }
}
// Selected system launchers. Preserve the screen, hardware controls and
// original silhouettes instead of tinting a flattened image of the sign.
copy('accessories-calculator',[saikot1,'e5e5e5 b3b3b3',graphite,'cacaca',ash,jade,white])
copy('utilities-system-monitor',[saikot1,jade,graphite])
copy('hwinfo',[nickel,saikot1,deep])
copy('org.cachyos.KernelManager',[jade])
copy('org.cachyos.scx-manager',[jade])
copy('cachy-update-blue',[jade,deep,white])
copy('filelight',[jade,nickel,ash])
copy('partitionmanager',[silver,milk,jade,'517e77 375953',ash,gold,grey,nickel,graphite,jade])
copy('LimineSnapperSync',[saikot1,jade,graphite])
copy('qv4l2',[nickel,black,screen,grey,graphite,screen,black,milk,grey,jade])
copy('qvidcap',[nickel,black,screen,amber,jade])
const tile=()=>slab(rect(8,8,112,112,25))
const slider=(y,x)=>[inset(rect(24,y-3.5,80,7,3.5),'ababab 818181'),
 detail(rect(24,y-3.5,x-23,7,3.5),jade),shape(circle(x,y,9.3),graphite,2.3,1.65,.85,.30)]
out['preferences-system']=[tile(),...slider(48,85),...slider(80,48)]
out['gnome-system-monitor']=[tile(),detail(rect(19,22,90,84,12),screen),detail(line('M24 64H42L50 51L60 81L72 42L82 64H104',5),'9fe8de 56b5aa')]
out['accessories-character-map']=[tile(),detail(path('M79 85Q72 95 59 95C33 95 32 64 58 61L78 59Q79 43 63 44Q53 44 45 49L42 39Q51 33 65 33Q91 33 91 56V94H79ZM78 69L61 71C46 73 49 85 60 85Q78 85 78 69ZM52 15H66L75 28H65Z'))]
out['gnome-logs']=[slab(rect(16,7,96,114,13)),detail(rect(16,7,96,27,10),jade),detail(rect(16,22,96,12),jade),
 detail(repeat(4,i=>circle(33,50+i*16,3.5)+rect(45,47+i*16,[50,37,48,29][i],6,3)),ash)]
out['gnome-clocks']=[slab(circle(64,64,56)),inset(repeat(12,i=>tr(rect(61.5,16,5,10,2.5),'rotate('+30*i+' 64 64)')),ash),
 detail(line('M44 48L64 64L84 34',6)),detail(line('M64 64L72 102',3)+circle(64,64,5),jade)]
out['plasmadiscover']=[shape(line('M42 35V29a22 22 0 0 1 44 0V35',7),ash),
 slab(rect(9,29,110,88,10),saikot1),detail(circle(42,43,4)+circle(86,43,4),grey),
 detail(path('M56 59L77 80L56 101L48 93L61 80L48 67Z')+circle(81,61,6)+circle(87,79,4)+circle(81,97,5),jade)]
out['preferences-system.small']=[tile(),...[[45,84],[83,44]].flatMap(([y,x])=>[
 inset(rect(22,y-5,84,10,5),grey),detail(rect(22,y-5,x-21,10,5),jade),detail(circle(x,y,12),graphite)])]
out['gnome-logs.small']=[slab(rect(16,7,96,114,13)),detail(rect(22,14,84,24,7),jade),
 detail(repeat(3,i=>rect(32,50+20*i,[64,54,39][i],8,4)),key)]
// Cast the outer shadow once, from the final silhouette in finish.cpp.
// Keep a little occlusion between parts, especially under keys and knobs.
// Some compact variants share layer objects with the large drawing.
for(const [id,layers] of Object.entries(out)){
 const binding=id==='folder'||id.startsWith('folder.')||id.startsWith('folder-')
 out[id]=layers.map((layer,i)=>{
   const shell=i===0||(binding&&i<4)||(i===1&&(id==='plasmadiscover'||id==='gnome-software'))
   return {...layer,shadow:shell ? 0 : (layer.shadow??.24)*.42,
     power:Math.min(layer.power??1, shell ? .49 : .62)}
 })
}
console.log(JSON.stringify(out))
