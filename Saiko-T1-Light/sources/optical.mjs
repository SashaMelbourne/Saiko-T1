// Alternate constructions for the normal and compact KDE sizes. Read the
// upstream paths and transforms from the same artwork as the Linux catalogue.
import {readFileSync} from 'node:fs'
const catalog=JSON.parse(readFileSync(new URL('linux.json',import.meta.url)))
const source=key=>readFileSync(new URL('artwork/'+catalog[key].artwork,import.meta.url),'utf8')
export function paths(key){
 const byId={},all=[]
 for(const m of source(key).matchAll(/<path\b[^>]*>/g)){
   const d=m[0].match(/\bd="([^"]+)"/)?.[1],id=m[0].match(/\bid="([^"]+)"/)?.[1]
   if(d)all.push(d)
   if(id)byId[id]=d
 }
 return {byId,all}
}
export function optical({models,R,C,E,P,L,G,at,rot,repeat,satin,pearl,lip,graphite,steel}){
 const result={}
 const variant=(name,kind,layers)=>{
   if(!models[name]&&!catalog[name])throw Error('Missing icon '+name)
   const drawing=layers.flat(3).filter(Boolean)
   if(drawing.some(x=>/undefined|NaN/.test(x.svg)))throw Error('Missing vector path in '+name)
   result[name+'.'+kind]=drawing
 }
 const app=(name,...layers)=>variant(name,'optical',layers)
 const small=(name,...layers)=>variant(name,'small',layers)
 const face=(g,tone)=>satin(g,tone,3.8,1.4,.85,.21)
 const mark=(g,tone=pearl,bevel=1.5)=>satin(g,tone,bevel,1.3,.74,.34)
 const detail=(g,tone=pearl)=>satin(g,tone,.8,.42,.55,.13)

 // Kdenlive: keep the original play path and sample the clip lengths in
 // timeline order. Nine hairlines and the original playhead vanish at 16 px.
 const timeline=paths('kdenlive').all
 const lengths=timeline.slice(0,9).map(d=>Number(d.match(/h([\d.]+)/)?.[1]))
 if(timeline.length!==12 || !lengths.every(Number.isFinite))throw Error('Kdenlive artwork changed')
 const editor=compact=>{
   const bars=compact?[2,4,7]:[1,3,4,5,7]
   const height=compact?10:6.4, step=compact?17:10.4
   const clips=bars.map((i,j)=>{
     const w=(compact?9:5)+lengths[i]*.404
     return R((compact?51:53)-w,64+(j-(bars.length-1)/2)*step-height/2,w,height,height*.41)
   }).join('')
   const play=G(P(timeline[11]),'translate('+(compact?76:74)+' 64) scale('+
     (compact?'.47 .52':'.455 .47')+') translate(-1064.36 1501.8)')
   const head=compact?'M54 23H74Q77 23 75 26L66 40Q64 43 62 40L53 26Q51 23 54 23Z':
     'M56 26H72Q74.5 26 73 28.5L65.5 40Q64 42 62.5 40L55 28.5Q53.5 26 56 26Z'
   return [
     satin(R(7,7,114,114,27),'415873 172639',4.4,1.65,.95,.20),
     satin(clips,'b3defe 6db5fb',1.05,1.1,.72,.28),
     satin(play,'73baff 347ed1',1.9,1.65,.82,.35),
     satin(P(head)+L('M64 33V'+(compact?102:100),compact?8:4.8),'ff9885 f45856',1.15,1.15,.72,.30)]
 }
 app('kdenlive',editor(false))
 small('kdenlive',editor(true))

 // Keep the four coloured vector paths from FlightlessMango. All four
 // share the parent scale and a different translation in the source.
 const mango=source('mangohud'),fruit=paths('mangohud').byId
 const shape=id=>{
   const d=fruit['path'+id],before=mango.substring(0,mango.indexOf('d="'+d+'"'))
   const tr=Array.from(before.matchAll(/transform="translate\(([^)]+)\)"/g)).at(-1)[1]
   return G(P(d),'translate(64 64) scale(.466 -.466) translate(-1007 -593) translate('+tr+')')
 }
 app('mangohud',face(shape(2462),'ffb04b e68630'),mark(shape(2466),'ffb04b e68630'),
     mark(shape(2470)+shape(2474),'aad673 629542'))
 // The three seals share the master's head and nose, without the small
 // individual whiskers. Omit the pups at toolbar sizes.
 const seals=paths('podman-desktop').all
 const pod=face(P('M43 7H85Q92 7 96 12L120 43Q124 48 122 56L113 91Q112 97 106 100L70 118Q64 121 58 118L22 100Q16 97 15 91L6 56Q4 48 8 43L32 12Q36 7 43 7Z'),'965da4 563265')
 const seal=(x,y,s,body,coat,compact=false)=>{
    const place=g=>G(g,'translate('+x+' '+y+') scale('+s+') translate(-62.5 -46)')
    const eye=compact?5.3:4.7
    return [mark(place(body),coat,2.1),
      mark(place(C(46,42,eye)+C(79,42,eye)),'613d70 311d3f'),
      detail(place(P(seals[4]))),
      detail(place(P(seals[5])),'503756 322434'),
      !compact&&detail(place(C(44.6,40.5,1.3)+C(77.6,40.5,1.3)))]
 }
 const head=P(seals[1]),roundHead=P('M30 50Q31 16 62 16T95 50Q98 73 83 75H42Q27 75 30 50Z')
 app('podman-desktop',pod,seal(65,44,1.03,head,'faf7f1 cac4c8'),
    seal(40,79,.62,roundHead,'e7e3e1 bcb6bd'),seal(86,83,.65,roundHead,'e7e3e1 bcb6bd'))
 small('podman-desktop',pod,seal(64,58,1.26,roundHead,'fffcf6 d3ccda',true))

 // QjackCtl plug with the original split ferrule and insulated grip.
 const plug=(g,t)=>mark(rot(g,40,64,64),t,2.2)
 app('qjackctl',plug(P('M58 6Q64 2 70 6L76 11L73 19H55L52 11Z'),pearl),
     plug(R(52,21,24,44,3),steel),plug(R(51.5,29,25,4,1)+R(51.5,39,25,4,1),graphite),
     plug(R(41,54,46,68,8),'78797b 414245'),plug(R(41,53,46,10,3),'b9b9b6 878786'),
     plug(repeat(3,i=>R(47,93+7*i,34,3,1.5)),'4e4e50 333336'))
 app('tabby',face(C(64,64,57),'536575 304152'),
     mark(L('M32 36l30 17-30 17M45 79H81',7.4),'c6e5f4 91b8cf'))
 const phones=paths('audacity').byId
 const band=mark(G(P(phones.path4161)+P(phones.path4159)+P(phones.path2127),'translate(6 3) scale(.90625)'),'608ee0 3151a8',2.2)
 const wave=(heights,gap,w,color)=>mark(heights.map((h,i)=>R(64+(i-(heights.length-1)/2)*gap-w/2,75-h/2,w,h,w/2)).join(''),color,1.05)
 app('audacity',band,wave([36,58,78,50,68,46,32],9,7,'ffda66 e29640'),
     wave([12,23,36,19,30,16,10],9,7.2,'ed8267 d3524b'))
 small('audacity',band,wave([33,58,79,49,32],12,9,'ffdc76 eca34c'),wave([10,22,32,17,11],12,9.2,'ef826b cb4545'))
 const emu=paths('dolphin-emu').byId
 const dolphin=(d,compact=false)=>{
   const shape=compact?'<path d="'+d+'" stroke="black" stroke-width="32" stroke-linejoin="round"/>':P(d)
   return G(rot(G(shape,'translate(4 -4) scale(.117)'),14,64,64),'translate(-5 4)')
 }
 app('dolphin-emu',face(dolphin(emu.accent),'94eafa 2e90bb'),mark(dolphin(emu.main),'51c9e8 147bb6',1.85))
 small('dolphin-emu',face(dolphin(emu.accent,true),'94eafa 2e90bb'),mark(dolphin(emu.main,true),'51c9e8 147bb6',1.45))
 small('gnome-mahjongg',face(R(18,9,92,111,14),'60bf97 28865a'),
     face(R(18,6,92,101,14),'faf8f3 d2ceca'),
     mark(C(43,35,13)+C(85,78,13),'64acd8 2876a7'),mark(C(64,56,14),'e97974 bd4945'),
     mark(C(85,35,13)+C(43,78,13),'64bc88 268256'))
 const canvaC=P('M85 47C92 35 88 25 78 25C58 25 39 56 39 79C39 100 63 99 86 75Q95 66 97 76C86 95 69 105 51 105C26 105 19 82 28 57C38 28 57 14 77 14C96 14 103 29 96 43Q90 53 85 47Z')
 app('canva',detail(C(64,64,56)),face(G(paths('canva').all.map(P).join(''),'translate(6 6) scale(.90625)'),'33cfcd 1b9db3'))
 small('canva',face(C(64,64,57),'33cfcd 1b9db3'),mark(G(canvaC,'translate(9 12) scale(.87)')))
 // Compact folder badges leave enough negative space for 16–22 px.
 const folder=(key,sign)=>small('folder-'+key,models.folder,mark(at(sign,64,79,1.06)))
 folder('deb',L('M-3 21C-27 12-24-19-2-19C20-19 22 9 6 9Q-6 9-4-4',8.4))
 folder('rpm',L('M-20 11a21 21 0 1 1 40 0M0 5l15 5',8)+C(0,5,6.6))
 folder('appimage',L('M0-21V3M-14-9L0 5 14-9M-14 17H14',8.5))
 small('input-keyboard',models['input-keyboard'][0],mark(repeat(2,j=>repeat(5,i=>R(14+21*i,34+j*22,16,16,3)))+R(34,80,60,13,4),'c4c3c0 999996'))
 return result
}
