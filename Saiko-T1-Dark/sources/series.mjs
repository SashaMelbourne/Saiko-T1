import {applications} from './applications.mjs'

// Shared geometry for paired Dark and Light drawings. All lengths are in
// 128-unit design space. The exporter uses .small only up through 32 px.
const r=(x,y,w,h,t=0)=>'<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+t+'"/>'
const c=(x,y,t)=>'<circle cx="'+x+'" cy="'+y+'" r="'+t+'"/>'
const e=(x,y,a,b)=>'<ellipse cx="'+x+'" cy="'+y+'" rx="'+a+'" ry="'+b+'"/>'
const p=d=>'<path fill-rule="evenodd" d="'+d+'"/>'
const l=(d,w=6)=>'<path d="'+d+'" stroke="black" stroke-width="'+w+'" stroke-linecap="round" stroke-linejoin="round" fill="none"/>'
const g=(a,t)=>'<g transform="'+t+'">'+a+'</g>'
const rep=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('')
const rot=(a,angle,x=64,y=64)=>g(a,'rotate('+angle+' '+x+' '+y+')')
const lines=(x,y,widths,h=6,dy=14)=>widths.map((w,i)=>r(x,y+i*dy,w,h,h/2)).join('')
const ring=(x,y,a,w)=>l('M'+(x-a)+' '+y+'a'+a+' '+a+' 0 1 1 '+(a*2)+' 0a'+a+' '+a+' 0 1 1 '+(-2*a)+' 0',w)
const gear=(x,y,a,w,n)=>ring(x,y,a,w)+rep(n,i=>rot(r(x-w*.37,y-a-w,w*.74,w*.92,2.4),360*i/n,x,y))
const lock=(x,y,s)=>g(l('M-13 0V-10A13 13 0 0 1 13 -10V0',6)+r(-21,-4,42,27,6),'translate('+x+' '+y+') scale('+s+')')
const white='ffffff ececed',ink='4b4b4e 29292c',black='363638 1c1c1e'
const red='ec7160 bc3e40',gold='ffda68 e7a734',orange='ff995d e06136',steel='b4b5b7 77777a'
const blue='62bcf7 2878cc',purple='bf90e3 8759b4',green='9edc6a 51a240'
const sheet=p('M20 17Q20 7 30 7H76L108 38V111Q108 121 98 121H30Q20 121 20 111Z')
const fold=p('M76 7L108 38H85Q76 38 76 29Z')
export function series(light){
 const out={}
 const body=light?'fcfcfc d7d7d7':'5b5b5e 303033'
 const rim=light?'e7e7e8 b7b7ba':'838386 525255'
 const mark=light?'535353 292929':'fdfdfd e5e5e5'
 const sub=light?'9a9a9c 646466':'d9d9db a2a2a4'
 const jade=light?'41bdb1 168c83':'7cdfd3 33b4a9'
 const teal=light?'35a49b 106b65':jade
 const part=(svg,col=mark,b=1.6,z=1.05,shadow=light?.11:.23,power=light?.58:.71)=>{
   const [a,d=a]=col.split(' ')
   return {svg,a,c:d,b,z,power,shadow}
 }
 const shell=(svg,col=body)=>part(svg,col,3.8,light?1.95:2.1,light?.16:.23,light?.49:.78)
 const flat=(svg,col=mark)=>part(svg,col,.9,.42,light?.065:.13,.46)
 const well=(svg,col=black)=>part(svg,col,-1.45,0,0,.59)
 const tile=(col=body)=>shell(r(9,9,110,110,22),col)
 const art=(name,...layers)=>{
   if(out[name])throw Error('Repeated drawing '+name)
   out[name]=layers.flat().filter(Boolean)
 }
 // The calendar, planner and task list share the same binding.
 const cap=p('M9 46 V33 Q9 14 28 14 H100 Q119 14 119 33 V46Z')
 const pegs=part(r(31,7,10,23,5)+r(87,7,10,23,5),light?'66696a 363738':'fdfdfd c7cbcc',1.8,1.05,.17,.60)
 const calendar=(paint=jade)=>[shell(r(9,14,110,105,19)),part(cap,paint,2.4,.85,light?.08:.18,.55),pegs]
 art('korganizer',calendar(),part(p('M30 71C31 62 38 56 48 56C58 56 65 62 65 71C65 78 61 82 56 87L45 96H65V105H31V97L49 81Q55 75 55 71C55 67 52 65 48 65Q41 65 40 72Z M70 57H102V65L83 105H72L91 66H70Z'),mark,1.05,.45,.08,.51))
 art('plan',calendar('82cd93 46925c'),flat(r(25,63,52,13,5)),flat(r(49,87,53,13,5),'82cd93 46925c'))
 art('planwork',calendar('cfab81 947352'),flat(r(23,61,46,11,5)+r(23,84,24,11,5),sub),part(l('M61 87L75 100L104 65',10)))
 art('calindori',calendar(red),flat(rep(8,i=>i===5?'':r(25+22*(i%4),61+25*(i>>2),13,13,3)),sub),flat(r(46,85,15,15,4),red))
 art('gnome-calendar',shell(r(11,10,106,108,18)),part(p('M11 40V28Q11 10 29 10H99Q117 10 117 28V40Z'),jade),
   flat(rep(9,i=>i===4?'':c(36+28*(i%3),56+22*Math.floor(i/3),5.4)),sub),part(c(64,78,10),teal))
 art('korg-todo',shell(r(18,9,92,110,15)),flat(r(18,22,10,84,4),orange),
   flat(lines(40,30,[52,40],7,17),sub),part(l('M46 81L60 94L88 65',9),teal))
 const page=()=>[shell(sheet,'fdfdfd e2e2e2'),part(fold,'cccccd 909092',1.65,1.18)]
 art('text-calendar',page(),part(r(31,45,66,13,4),red),flat(rep(6,i=>r(34+23*(i%3),68+19*(i>2),13,11,2.5)),ink))
 art('text-x-preview',page(),flat(r(31,48,66,49,6),ink),flat(p('M36 91L54 69L67 82L74 75L92 91Z')+c(79,61,6),white))
 art('kwrite',page(),flat(lines(32,45,[49,37,23],5.7,14),ink),
   part(rot(r(79,38,19,64,3)+p('M79 101H98L88.5 117Z'),39,88.5,77),'6a6b6d 303033'),
   flat(rot(r(79,45,19,6,1),39,88.5,77),white))

 // Dial, mixer and output device. Preserve the three Phonon ribbons.
 const speaker=p('M38 56H45L58 46Q63 43 63 48V82Q63 87 58 84L45 74H38Q35 74 35 71V59Q35 56 38 56Z')
 for(const compact of [false,true]){
   const w=compact?9:7
   art('org.pulseaudio.pavucontrol'+(compact?'.small':''),
     shell(c(64,65,46),light?'fcfcfc dedede':'606064 323236'),
     part(l('M103.6 25.4 A56 56 0 0 1 103.6 104.6',w),light?'bdbdbf a6a6a8':'696a6d 4f5054',1,.4,.06,.36),
     part(l('M24.4 104.6 A56 56 0 0 1 103.6 25.4',w),jade,1.4,.5,.13,.48),
     part(compact?g(speaker+l('M76 51Q90 65 76 79',8),'translate(-5 -10) scale(1.16)'):speaker+l('M73 57Q81 65 73 73M81 49Q97 65 81 81',5.7),mark,1,.6,.1,.51))
 }
 const cone=(x,y,a,hue)=>[well(c(x,y,a)),part(c(x,y,a*.77),'79797b 454548',2,.8),part(c(x,y,a*.35),hue)]
 art('kmix',shell(r(17,8,94,112,17)),cone(64,50,33,mark),well(r(31,96,66,7,3.5),light?steel:black),
   part(r(31,96,43,7,3.5),teal),part(c(74,99.5,9),mark))
 art('audio-speakers',shell(r(22,7,84,114,14)),well(c(64,30,13)),part(c(64,30,7),'efefef b6b6b6'),cone(64,79,33,jade))
 const wave=p('M0 5C16 -13 33 12 54 0C37 21 21 0 0 5Z')
 art('phonon-gstreamer',tile(),well(c(64,64,44)),...[red,green,'888af5 5951cb'].map((col,i)=>part(g(wave,'translate('+(37+i*3)+' '+(41+18*i)+')'),col)))
 art('mixxx',shell(c(64,64,56),'77787a 3e3e41'),well(c(64,64,33)),part(ring(64,64,25,11),orange),part(c(64,64,11),steel))
 art('juk',shell(c(64,64,56),'55565b 26272b'),flat(p('M70 38L84 15L99 25L81 44ZM58 90L44 113L29 103L47 84Z'),'64656a 45454a'),part(c(64,64,20),orange),well(c(64,64,6)))
 art('gnome-sound-recorder',tile(),well(r(19,22,90,44,9)),
   flat([10,23,35,17,26,13,7].map((h,i)=>r(25+i*12,44-h/2,6,h,3)).join(''),'a2e991 5bbe6a'),part(c(64,91,16),red))
 const note=p('M53 51L85 42V77A11 10 0 1 1 77 68V55L61 60V84A11 10 0 1 1 53 75Z')
 art('soundconverter',shell(c(64,64,56),'a4dc65 559532'),
   flat(l('M27 67A38 38 0 0 1 79 29M17 56L27 68L37 56M101 61A38 38 0 0 1 49 99M91 72L101 60L111 72',6),white),part(note,'916bc2 573887'))
 art('rhythmbox',shell(r(20,7,88,114,14),rim),well(c(64,55,36)),part(c(64,55,27),gold),part(c(64,55,12),black),flat(r(40,101,48,6,3),ink))
 art('gnome-music',shell(r(13,13,102,102,17),rim),well(c(64,64,54)),part(c(64,64,45),'fff390 e9c84e'),well(c(64,64,19)),part(c(64,64,13),white))
 art('helvum',shell(r(8,19,112,90,16)),well([33,64,95].map(x=>c(x,42,11)+c(x,86,11)).join('')),
   flat(c(33,86,6)+c(64,42,6)+c(95,42,6)+c(64,86,6),red),
   part(l('M33 42C33 76 95 52 95 86',8)+c(33,42,9)+c(95,86,9),blue))
 for(const headset of [false,true]){
   const band=part(l('M17 80V58A47 47 0 1 1 111 58V80',12),light?steel:'c6c6c8 828285')
   const cup=part(r(8,61,25,40,11)+r(95,61,25,40,11),light?'dedee0 a3a3a4':'d5d5d5 89898c')
   const pads=part(r(23,55,21,53,9)+r(84,55,21,53,9),light?ink:'828285 46464a',2.4,1.3)
   art(headset?'audio-headset':'audio-headphones',band,cup,pads,
     headset&&part(l('M109 86V92Q109 114 83 114H65',7.4),mark),headset&&part(r(49,106,29,15,7.5),mark))
 }

 // Hardware, mail and security. Leave enough plain surface around a badge
 // to keep it separated from the mechanics even at 16 px.
 art('drive-harddisk-encrypted',shell(r(10,18,108,102,13),light?'c7c7c9 969698':'939396 575759'),
   shell(p('M17 18Q19 10 29 10H99Q109 10 111 18L118 86Q119 97 108 97H20Q9 97 10 86Z'),light?'fbfbfb dcdcdc':'d7d7d7 a6a6a6'),
   part(c(51,48,29),white),well(c(51,48,8),ink),part(l('M62 65L74 45',7),ink),
   flat(r(23,105,35,6,3),black),part(lock(95,87,1.22),light?'218a82 055650':'5accc1 177b74',2,1.6,.24),
   flat(c(95,92,5)+r(92.6,92,4.8,12,2),white))
 const tab=p('M7 30Q7 15 22 15H42Q49 15 54 20L59 25Q61 27 66 27H107Q121 27 121 41V98Q121 112 107 112H21Q7 112 7 98Z')
 art('plasmavault',shell(tab,light?steel:'807f82 4d4d50'),flat(r(14,34,100,61,6),white),
   shell(r(5,43,118,71,13),light?'f3f3f4 c4c4c6':'66666a 37373a'),
   part(l('M44 69V51A20 20 0 0 1 84 51V69',10),mark),
   part(r(34,62,60,44,10),teal,2.1,1.15),flat(c(64,80,6)+r(61,80,6,15,3),white))
 const env=r(6,23,116,82,12)
 art('ktnef',shell(env,'f1f1f2 bbdbef'),flat(l('M10 36L64 73L118 36',4.5),'8eb7d5 4679a0'),
   part(l('M89 77L60 106A18 18 0 0 1 34 80L85 29A13 13 0 0 1 104 48L57 95A7.5 7.5 0 0 1 46 84L84 46',8),'4da8ed 1466af',1.8,1.2,.27))
 art('calamares',shell(r(10,10,108,83,14),purple),part(l('M64 28V73 M44 54L64 74L84 54',10),white),
   shell(r(8,89,112,29,10),rim),flat(r(26,101,76,5,2.5),sub),part(r(26,101,38,5,2.5)+c(26,103.5,6)+c(64,103.5,6),blue))
 art('ubiquity-kde',shell(c(64,50,43),'52bdd6 198c85'),part(l('M64 27V72 M45 54L64 73L83 54',9),white),
   shell(p('M9 99L22 72H32L24 96H104L96 72H106L119 99V110Q119 117 111 117H17Q9 117 9 110Z'),rim),flat(r(35,104,58,6,3),'237d80 176669'))
 art('cachyos-pi',shell(p('M16 49L64 30L112 49V91Q112 95 108 97L68 118Q64 120 60 118L20 97Q16 95 16 91Z'),'52c7be 20968d'),
   flat(p('M64 67L112 47V91Q112 95 108 97L68 118L64 119Z'),'34aaa1 157e78'),
   flat(p('M16 47L64 23L112 47L64 71Z'),'298c84 23716e'),
   part(p('M16 47L5 30Q3 26 7 24L44 8Q48 6 50 10L64 23Z M64 23L78 10Q80 6 84 8L121 24Q125 26 123 30L112 47Z'),'70d5ca 319e95'),
   part(p('M16 47L64 71L51 89Q49 92 44 90L5 70Q2 68 4 65Z M64 71L112 47L124 65Q126 68 123 70L84 90Q79 92 77 89Z'),'84e1d6 4cbaaf',1.8,1.1))
 const link=light?'828284 545458':'dfdfe0 bcbcbf'
 art('kalzium',part(l('M31 64L89 28V100Z',12),link),
   part(c(30,64,24),light?ink:'9c9da1 696a70',3.3),part(c(90,28,23),'6467f1 3033b9',3.3),part(c(90,100,23),'ec5550 a22126',3.3))
 // One recognisable motif per application in place of a miniature window.
 art('kdesvn',shell(r(10,10,108,108,18),'749ad8 385998'),part(l('M32 29V99M32 79Q91 79 91 30',7),white),
    part(c(32,32,11)+c(32,95,11)+c(91,30,11),white))
 art('kipi-dngconverter',shell(r(7,22,114,84,15),'e66a74 b92c3f'),
    part(l('M20 45V83H27C46 83 46 45 27 45Z M52 83V45L73 83V45 M106 48C82 33 77 95 106 81V66H98',6.5),white))
 const vista=p('M8 28Q8 23 14 25Q64 44 114 25Q120 23 120 28V100Q120 105 114 103Q64 84 14 103Q8 105 8 100Z')
 art('kipi-panorama',shell(vista,'59d0f0 167aba'),flat(c(91,53,10),gold),
   part(p('M8 84L36 51L66 82L78 68L92 78L120 55V100Q120 105 114 103Q64 84 14 103Q8 105 8 100Z'),'f8d679 b97e3e'))
 art('utilities-log-viewer',tile(),part(c(30,39,7.5),teal),flat(r(46,35,57,8,4)+r(23,60,80,8,4)+r(23,85,58,8,4)))
 // Optical simplifications of detailed original illustrations.
 art('artikulate.small',shell(c(64,68,50),blue),flat(ring(64,68,48,6)+l('M16 68H112 M64 20C28 46 28 90 64 116C100 90 100 46 64 20Z',6),white),
   part(p('M8 11H70V56H49L33 69V56H8Z'),green),flat(c(24,34,4)+c(39,34,4)+c(54,34,4),white))
 art('kcachegrind.small',shell(gear(64,64,45,17,10),light?'acadae 616164':'f3f3f3 bbbbbb'),part(c(64,64,39),ink),part(p('M64 25A39 39 0 0 1 92 92L64 64Z'),blue),flat(l('M64 32V64L85 85',6),white))
 const tentacles=rep(4,i=>rot(l('M64 69Q51 95 64 112',13),-43+29*i,64,60))
 art('cuttlefish.small',part(e(64,55,57,36),'d293ce 88537e'),part(tentacles,gold),
   shell(p('M22 68Q22 10 64 10Q106 10 106 68Q64 86 22 68Z'),'ffda7e e5a140'),
   flat(c(47,32,7)+c(64,43,7)+c(80,30,7),'b66ea5 85436d'),part(c(33,62,6)+c(95,62,6),ink))
 // GNOME control surfaces use the same height and rounded shoulders.
 art('gnome-software',part(l('M44 32V26A20 17 0 0 1 84 26V32',8),sub),shell(r(9,27,110,91,14)),
   part(r(31,53,25,25,6),'ef8187 c3435a'),part(c(81,54,14),'be98da 805fb6'),
   part(p('M83 71Q87 69 87 74V98Q87 103 83 101L62 89Q57 86 62 83Z'),'70bced 3f82cd'))
 art('gnome-tweaks',tile(),part(r(25,28,78,29,14.5),teal),well(r(25,71,78,29,14.5),light?steel:black),
   part(c(87,42.5,11.8)+c(41,85.5,11.8),white,2.4,1.3,.19))
 art('gnome-calculator',shell(r(17,7,94,114,15)),well(r(26,16,76,25,6)),
   flat(p('M82 21H94V36H82Z M85 24V33H91V24Z'),white),
   part(rep(3,i=>rep(3,j=>r(26+j*19,49+22*i,15,16,5))),light?'838386 535357':'9e9ea1 6e6e72'),
   part(r(84,49,18,60,6),teal),flat(r(87,73,12,3,1.5)+r(87,81,12,3,1.5),white))
 art('gnome-calculator.small',shell(r(17,7,94,114,15)),well(r(26,16,76,25,6)),
   part(rep(2,i=>rep(2,j=>r(26+j*26,50+32*i,20,24,5))),light?ink:steel),
   part(r(78,50,24,56,6),teal),flat(r(82,71,16,4,2)+r(82,81,16,4,2),white))
 // Qt keeps the two clipped corners and its green. The inner counters
 // of D and A stay open when rasterised on a 16 px launcher row.
 const qt=shell(p('M9 39L27 21H119V89L101 107H9Z'),'77ce77 29a04f')
 const D=p('M45 41H62Q84 41 84 64Q84 87 62 87H45Z M55 50V78H62Q74 78 74 64Q74 50 62 50Z')
 const V=p('M65 43H75L84 74L94 43H104L90 85H79Z')
 const letters={designer:D,linguist:p('M49 41H59V78H82V87H49Z'),
   qdbusviewer:g(D,'translate(-17 6.4) scale(.9)')+V,
   assistant:p('M42 87L58 41H70L86 87H75L72 78H56L53 87Z M59 70H69L64 53Z')}
 for(const [name,letter] of Object.entries(letters)){
   art(name,qt,part(letter,white,1.25,.84))
   art(name+'.small',qt,flat(name==='qdbusviewer'?
     p('M23 41H38Q59 41 59 64Q59 87 38 87H23Z M34 51V77H38Q48 77 48 64Q48 51 38 51Z')+
     p('M64 41H76L85 72L94 41H106L91 87H78Z'):
     g(letter,'translate(-6.4 -6.4) scale(1.1)'),white))
 }
 // A shared baseline and more weight in the upper half.
 art('massif-visualizer',flat(l('M15 15V106H114',6)+p('M6 22L15 6L24 22ZM106 97L123 106L106 115Z'),sub),
   part(p('M27 81L62 63L87 29L109 20V96H27Z'),'96cffb 4a8ccf'),
   part(p('M27 69L58 45L83 75L109 59V96H27Z'),'f6add5 c466a8'),
   flat(l('M27 69L58 45L83 75L109 59',4),'c63d83 9b2462'))
 art('zanshin',shell(p('M20 56H108L121 102V111H7V102Z'),rim),well(p('M26 61H102L111 96H17Z'),'547a89 274452'),
   flat(g(ring(64,77,29,4)+ring(64,77,16,4),'translate(0 52) scale(1 .33)'),'91b9c9 6598ac'),
   part(p('M64 12C63 20 48 30 48 41A16 16 0 1 0 80 41C80 30 65 20 64 12Z'),'97d8f6 4387ae'))
 applications({light,art,r,c,e,p,l,g,rep,rot,ring,gear,part})
 for(const [key,layers] of Object.entries(out)){
   if(!layers.length||layers.some(o=>!o.svg||/undefined|NaN/.test(o.svg)||![o.a,o.c].every(k=>/^[a-f0-9]{6}$/.test(k))))throw Error('Invalid layers for '+key)
 }
 return out
}
