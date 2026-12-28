import {readFileSync,readdirSync} from 'node:fs'
import {series} from './series.mjs'
import {optical} from './optical.mjs'
// 128-unit construction drawings. Each part describes its silhouette,
// upper-left and lower-right colors, edge radius and lift above the surface.
const models = {}
const paired = series(false)
const ivory='fbf9f4 e2e1e2', milk='fffefd e8e6e2', snow='ffffff e6eaf0'
const smoke='676b75 35383e', dark='53555c 2b2c31', ink='333942 191d24', black='242932 15191e'
const slate='818993 434c59', fog='e1e4e6 a5acb6', silver='c5cbd0 868b91', sand='f2d5a5 d89d69'
const navy='596382 303654', denim='6893bc 335580', blue='7cbaef 397fc5', sky='7dd8ec 368dce'
const teal='67d8ce 238e89', mint='92e4c9 47a289', green='88c98e 479465', lime='b4d761 6da033'
const plum='a39bdc 625b9d', violet='b597cb 735190', rose='ee9aab bd5679', red='ed8272 b34249'
const tangerine='ffc47e e17e42', sun='ffdd88 e7a64e', berry='d87c85 963655', cacao='967765 523f39'
const R=(x,y,w,h,r=0)=>'<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+r+'"/>'
const C=(x,y,r)=>'<circle cx="'+x+'" cy="'+y+'" r="'+r+'"/>'
const E=(x,y,rx,ry)=>'<ellipse cx="'+x+'" cy="'+y+'" rx="'+rx+'" ry="'+ry+'"/>'
const P=d=>'<path fill-rule="evenodd" d="'+d+'"/>'
const L=(d,w=5)=>'<path fill="none" stroke="black" stroke-width="'+w+'" stroke-linecap="round" stroke-linejoin="round" d="'+d+'"/>'
const G=(svg,tr)=>'<g transform="'+tr+'">'+svg+'</g>'
const at=(g,x=64,y=64,s=1)=>G(g,'translate('+x+' '+y+') scale('+s+')')
const rot=(g,ang,x=64,y=64)=>G(g,'rotate('+ang+' '+x+' '+y+')')
const repeat=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('')
const part=(svg,color,b=2,z=1.6,power=1)=>{let [a,c=a]=color.split(' ');return {svg,a,c,b,z,power}}
const plate=(color,w=112,h=w,r=25,x=64-w/2,y=64-h/2)=>part(R(x,y,w,h,r),color,6,2.4)
const badge=(g,color=ivory,b=2,z=2.1)=>part(g,color,b,z)
const save=(name,...layers)=>{if(models[name])throw Error(name); models[name]=layers.flat(3).filter(Boolean)}
const dots=(x,y,n,gap,r)=>repeat(n,i=>C(x+gap*i,y,r))
const lines=(x,y,widths,gap=9,h=4)=>widths.map((w,i)=>R(x,y+i*gap,w,h,h/2)).join('')
const shine=(g,color)=>part(g,color,.75,.3,.65)
const grooves=(g,color=ink)=>part(g,color,-1.7,0)
const ring=(x,y,r,t)=>L('M'+(x-r)+' '+y+'a'+r+' '+r+' 0 1 1 '+(r*2)+' 0a'+r+' '+r+' 0 1 1 '+(-2*r)+' 0',t)
const gear=(r=25,inner=9,teeth=8)=> {
 let pts=[]
 for(let i=0;i<teeth;i++)for(let [f,m] of [[-.5,.8],[-.27,.8],[-.17,1],[.17,1],[.27,.8]]){
  let a=(i+f)*2*Math.PI/teeth
  pts.push((Math.cos(a)*r*m).toFixed(2)+' '+(Math.sin(a)*r*m).toFixed(2))
 }
 return P('M'+pts.join('L')+'Z M'+inner+' 0 A'+inner+' '+inner+' 0 1 0 -'+inner+' 0 A'+inner+' '+inner+' 0 1 0 '+inner+' 0')
}
const mountain=P('M-25 12L-11 -7L0 6L9 -4L25 16H-25Z')+C(10,-12,5)
const house=P('M-25 0Q-28 -3 -24 -6L-3 -23Q0 -25 3 -23L24 -6Q28 -3 25 0H19V17Q19 21 15 21H6V5H-6V21H-15Q-19 21 -19 17V0Z')
const clock=ring(0,0,20,5)+L('M0 -12V1L10 7',5)
const note=P('M-10 -16L19 -22V10A9 8 0 1 1 13 3V-10L-5 -6V15A9 8 0 1 1 -11 8V-14Q-11 -16 -10 -16Z')
const play=P('M-12 -18Q-12 -23 -7 -20L20 -3Q25 0 20 3L-7 20Q-12 23 -12 18Z')
const star=P('M-3 -22Q0 -28 3 -22L9 -11L22 -9Q28 -8 23 -3L14 6L16 19Q17 24 11 22L0 16L-11 22Q-17 24 -16 19L-14 6L-23 -3Q-28 -8 -22 -9L-9 -11Z')
const pad=P('M-26 8L-21 -10Q-18 -18 -9 -15H9Q18 -18 21 -10L26 8Q28 22 17 17L9 10H-9L-17 17Q-28 22 -26 8Z M-17 -5H-13V-9H-9V-5H-5V-1H-9V3H-13V-1H-17Z M8 0a2.8 2.8 0 1 0 .1 0 M15 -6a2.8 2.8 0 1 0 .1 0')
const people=C(-7,-8,10)+C(12,-7,7)+P('M-25 15Q-24 2 -7 2Q10 2 11 15Q11 18 7 18H-21Q-25 18 -25 15M9 2Q25 0 25 13V15H15Q15 7 9 2Z')
const grid=R(-18,-18,15,15,4)+R(3,-18,15,15,4)+R(-18,3,15,15,4)+R(3,3,15,15,4)

const down=L('M0 -22V7 M-12 -4L0 8L12 -4 M-19 10V17Q-19 20 -15 20H15Q19 20 19 17V10',6)
const cloud=P('M-15 14A11 11 0 0 1 -15 -8A15 15 0 0 1 14 -6A10 10 0 1 1 16 14Z')
const lock=L('M-11 -2V-10A11 11 0 0 1 11 -10V-2',5)+P('M-18 -2Q-18 -5 -14 -5H14Q18 -5 18 -2V17Q18 20 14 20H-14Q-18 20 -18 17Z M-2 9V14H2V9A4 4 0 1 0 -2 9')
const code=L('M-12 -11L-24 0L-12 11M12 -11L24 0L12 11M5 -17L-5 17',5.5)
const globe=ring(0,0,21,4.2)+L('M-20 0H20 M0 -20C-13 -8 -13 8 0 20C13 8 13 -8 0 -20Z',3.4)
const lens=(x,y,r)=>[part(C(x,y,r),slate,3,1),part(C(x,y,r*.87),ink,-2,0),part(C(x,y,r*.68),'315874 202138',4,.3),part(C(x,y,r*.43),'1f243e 101220',2,.2),shine(C(x-r*.2,y-r*.25,r*.16),'bcf0ff 6a9ba8'),shine(C(x+r*.26,y+r*.25,r*.08),plum)]
// Folder family: a single raised mark on a graphite cover.
const robot=P('M-25 12A25 24 0 0 1 25 12Z M-13 3a3 3 0 1 0 6 0a3 3 0 1 0 -6 0 M7 3a3 3 0 1 0 6 0a3 3 0 1 0 -6 0')+L('M-13 -6L-19 -16M13 -6L19 -16',4)
const printerMark=R(-15,-21,30,10,2)+P('M-20 -7H20Q24 -7 24 -3V9Q24 12 20 12H18V3H-18V12H-20Q-24 12 -24 9V-3Q-24 -7 -20 -7Z')+R(-14,7,28,14,2)
const carton=R(-23,-19,46,9,2)+P('M-20 -6H20V16Q20 19 17 19H-17Q-20 19 -20 16Z M-8 -1V4H8V-1Z')
const controls=L('M-20 -10H20M-20 10H20',4)+C(-8,-10,7)+C(8,10,7)
const ocean='476e96 223f60'
// One sheet of warm paper behind a plain, softly rounded front.
const folderBack=P('M7 30Q7 15 22 15H42Q49 15 54 20L59 25Q61 27 66 27H107Q121 27 121 41V98Q121 112 107 112H21Q7 112 7 98Z')
const folderFace=R(5,43,118,71,13)
// Stop the open binding and sheet behind the flap, above its tapered corners.
const folderOpenBack=P('M10 30Q10 15 25 15H43Q50 15 55 20L60 25Q62 27 67 27H103Q118 27 118 42V74H10Z')
const folderOpen=P('M4 64Q2 50 16 50H112Q126 50 124 64L117 103Q115 114 103 114H25Q13 114 11 103Z')
const graphite='48494b 313234', lip='5c5d5f 3a3b3d', pearl='f8f6f1 e6e3df'
// Like the approved Fortnite tile, use a broad satin face with a narrow
// bevel. Keep the low contact shadow independent of the bevel lighting.
const satin=(shape,color,radius,lift,power,shadow)=>({...part(shape,color,radius,lift,power),shadow})
function folder(name,mark='',front=graphite,back=lip){
 const open=name==='folder-open'
 save(name,satin(open?folderOpenBack:folderBack,back,2.35,1.25,.65,.16),
      satin(open?R(16,35,96,39,6):R(14,34,100,66,6),pearl,.9,.55,.49,.15),
      satin(open?folderOpen:folderFace,front,2.5,1.28,.68,.22),
      mark&&satin(at(mark,64,78.5,.9),name==='folder-favorites'?sun:pearl,.87,.82,.59,.26))
}
folder('folder')
folder('folder-open','','505153 323335')
// Keep the explicit colour labels available in Dolphin.
const tags={
 blue:[blue,denim],cyan:['71ced5 358496','509ca7 256475'],red:[red,'b9534f 862e33'],green:[green,'468766 205949'],
 violet:[plum,'7868b1 50467d'],orange:[tangerine,'c38754 8d5941'],pink:[rose,berry],grey:['949494 575757','747474 414141'],
 yellow:[sun,'d19944 ad6530'],brown:['bb9373 815842',cacao],black:['323235 1e1e20','434345 252526'],
 magenta:['cf83c3 9f488f','ad64a1 813875'],turquoise:[teal,'348d87 165e58']
}
for(const [name,[front,back]] of Object.entries(tags))folder('folder-'+name,'',front,back)
const marks={
 documents:lines(-19,-16,[38,38,24],13,6),
 downloads:L('M0 -19V18M-15 3L0 18L15 3',7),
 pictures:P('M-25 16L-9 -9L3 7L11 -3L25 16Z')+C(11,-12,5.5),
 music:E(-7,12,10.5,8.5)+P('M-3 12V-16L18 -21V-10L3 -7V12Z'),
 videos:play,publicshare:people,templates:grid,games:pad,
 network:ring(0,0,20,4.7)+L('M-19 0H19M0 -20Q-17 0 0 20Q17 0 0 -20Z',4),
 git:L('M-11 -15V16M-11 5Q11 5 11 -10',5)+C(-11,-15,6)+C(-11,16,6)+C(11,-11,6),
 cloud,favorites:star,recent:clock,locked:lock,system:gear(23,9,6),home:house,
 desktop:R(-22,-16,44,28,5)+R(-13,15,26,5,2.5),root:L('M-3 -18L-12 18M12 -18L3 18M-16 -7H19M-19 7H16',5),
 mail:P('M-23 -10L0 5L23 -10V12Q23 16 19 16H-19Q-23 16 -23 12Z M-21 -15H21L0 -1Z'),
 print:printerMark,archive:carton,html:L('M-7 -12L-20 0L-7 12M7 -12L20 0L7 12',6),
 important:R(-4,-21,8,27,3)+C(0,16,4.5),android:robot,
 // Use broad silhouettes for the small special-purpose badges.
 deb:L('M1 21C-13 18-21 7-19-6C-16-26 14-28 18-8C22 10 0 15-6 3C-10-6 1-13 6-5',5.9),
 rpm:L('M-21 12a22 22 0 1 1 42 0M0 5l15 5',6.3)+C(0,5,5.8),
 appimage:P('M-5-23H5V-14H14L0 0-14-14H-5Z')+at(gear(14,5,6),0,12),
 extension:P('M-20-17H-6a6 6 0 1 1 12 0H18V-5a6 6 0 1 1 0 12V19H5a6 6 0 1 0-12 0H-20V6a6 6 0 1 0 0-12Z'),
 book:P('M-18 -16Q-18 -21 -13 -21H16V21H-13Q-18 21 -18 16Z M-12 11Q-16 14 -12 16H11V11Z'),
 build:L('M-15 15L5 -5',10)+P('M10 -21A12 12 0 1 0 21 -10L13 -5L5 -13Z'),
 calculate:L('M-19 1H-13L-6 15L5 -14H19',5.5),
 chart:R(-19,0,9,17,2)+R(-4.5,-18,9,35,2)+R(10,-9,9,26,2),
 comic:P('M-22 -10Q-22 -16 -16 -16H16Q22 -16 22 -10V6Q22 12 16 12H-4L-15 21V12Q-22 12 -22 6Z'),
 crash:L('M-14 -14L14 14M14 -14L-14 14',7),
 database:E(0,-12,18,7)+P('M-18 -5Q0 5 18 -5V3Q0 14 -18 3Z M-18 8Q0 18 18 8V15Q0 26 -18 15Z'),
 design:L('M-17 18L0 -16L17 18M-9 5H9',5)+C(0,-15,6),
 drawing:rot(R(-6,-23,12,8,2)+P('M-6 -12H6V14L0 23L-6 14Z'),42,0,0),
 'image-people':C(0,-10,10)+P('M-19 18Q-19 2 0 2Q19 2 19 18Z'),
 java:P('M-19 -5H11V8Q11 20 -4 20Q-19 20 -19 8Z')+L('M11 -2H15A6 6 0 0 1 15 10H11 M-5 -12Q-10 -16 -5 -21',4),
 log:C(-16,-12,3)+C(-16,0,3)+C(-16,12,3)+lines(-6,-15,[26,26,18],12,6),
 notes:P('M-17 -20H17V6L3 20H-17Z M-9 -11V-6H9V-11Z M-9 0V5H3V0Z'),
 paint:P('M-12 3L13 -19Q19 -24 21 -18Q22 -15 18 -11L-3 11Z M-6 14Q-7 22 -23 20Q-19 18 -18 12Q-15 4 -6 14Z'),
 sign:rot(P('M-10 -20H10V-13H-10Z M-10 -9H10L15 2L2 21V7A5 5 0 1 0 -2 7V21L-15 2Z'),43,0,0),
 tar:repeat(4,i=>R(i%2?-1:-9,-21+i*6,10,5,1.3))+P('M-9 4H9V21H-9Z M-4 10V16H4V10Z'),
 presentation:R(-23,-18,46,6,2)+R(-18,-9,36,21,2)+R(-3,12,6,9,2),
 table:R(-21,-17,42,7,2)+repeat(2,j=>R(-21,-6+j*13,12,10,2)+R(-5,-6+j*13,26,10,2)),
 temp:P('M-16 -19H16V-14L4 0L16 14V19H-16V14L-4 0L-16 -14Z'),
 unlocked:R(-17,-2,34,23,4)+L('M10 0V-10A10 10 0 0 0 -10 -10',5),
 windows:R(-20,-17,18,15)+R(2,-17,18,15)+R(-20,2,18,15)+R(2,2,18,15)
}
for(const [name,mark] of Object.entries(marks))folder('folder-'+name,mark)
// Take just the uncoloured KDE pictogram from the 64-unit source and
// raise it above the graphite front, like the other ceramic badges.
const placeMarks=new URL('artwork/Breeze/places/',import.meta.url)
for(const file of readdirSync(placeMarks).sort()){
 if(file.slice(7,-4) in marks)continue
 const source=readFileSync(new URL(file,placeMarks),'utf8')
 const glyph=source.match(/<path\b[^>]*fill:currentColor;fill-opacity:0\.6[^>]*>/g)
 if(glyph?.length!==1)throw Error('Missing folder symbol '+file)
 const d=glyph[0].match(/\bd="([^"]+)"/)[1]
 const thick=['extension','library','mac','language'].includes(file.slice(7,-4))
 const mark=thick?P(d)+L(d,.74):P(d)
 folder(file.slice(0,-4),G(mark,'scale(2.02) translate(-32 -37)'))
}
// Places use the same satin graphite and warm ceramic as folders.
const saikot1=(shape,material=pearl)=>satin(shape,material,1.05,.95,.66,.28)
const shell=(shape,material=graphite)=>satin(shape,material,2.55,1.25,.78,.2)
const steel='bcbcb9 838383', ash='858586 555557', shadowGrey='343436 19191a'
save('user-home',shell(P('M20 53L64 17L108 53V102Q108 114 96 114H32Q20 114 20 102Z')),
     satin(P('M9 49L57 10Q64 4 71 10L119 49Q125 54 120 60Q115 66 109 61L64 25L19 61Q13 66 8 60Q3 54 9 49Z'),'7a7978 555557',1.45,.95,.62,.22),
     saikot1(R(49,67,30,47,5),'b8b6b2 908e8a'),part(C(72,91,2.3),graphite,-.7,0))
function monitor(name,mark=''){
 save(name,satin(R(54,85,20,24,3),ash,1.25,.6,.7,.15),
      saikot1(R(32,105,64,7,3.5),steel),
      shell(R(5,14,118,83,12),lip),
      satin(R(11,20,106,70,7),'49494a 252527',-1.6,0,.68,0),
      mark&&saikot1(at(mark,64,55,1.03)))
}
monitor('user-desktop',marks.pictures)
monitor('computer')
// Both states share the same rim and recessed slots, even at small sizes.
const binTrim='8e8d8a 676769'
const binBody=[
 shell(P('M18 37H110L103 104Q102 117 89 117H39Q26 117 25 104Z'),'606063 3c3c3f'),
 satin(L('M50 58l1 39M78 58l-1 39',7.5),'29292b 1c1c1d',-1.7,0,.75,0),
 satin(R(12,30,104,12,5.75),binTrim,1.9,1.2,.7,.33)
]
save('user-trash',satin(L('M46 30V22Q46 15 54 15H74Q82 15 82 22V30',7.5),binTrim,1.4,.74,.65,.2),binBody)
save('user-trash-full',
 satin(rot(R(56,15,43,32,3.8),13,77,32),'bbb9b6 92908d',1.25,1,.65,.15),
 satin(rot(R(30,13,46,36,3.8),-10,53,30),'eeeae4 d3d0ca',1.35,1,.65,.29),binBody)
save('user-identity',shell(C(64,64,56)),saikot1(at(marks['image-people'],64,64,1.84)))
// Device silhouettes
save('input-gaming',part(at(P('M-54 15L-44 -20Q-39 -36 -22 -33L-10 -30H10L22 -33Q39 -36 44 -20L54 15Q61 49 37 37L21 21H-21L-37 37Q-61 49 -54 15Z'),64,62),smoke,6,3),badge(R(25,51,26,9,3)+R(33.5,42.5,9,26,3),milk,1.7,1.7),part(C(92,45,5),sun),part(C(102,55,5),red),part(C(82,55,5),mint),part(C(92,65,5),pearl),grooves(R(57,66,14,4,2)))
save('drive-harddisk',plate(slate,108,94,12,10,26),part(P('M17 18Q19 10 29 10H99Q109 10 111 18L118 86Q119 97 108 97H20Q9 97 10 86Z'),fog,5,1.7),part(C(64,53,35),silver,-3,0),part(C(64,53,28),ivory,3,1),part(C(64,53,9),slate,-2,0),part(rot(R(77,47,10,42,5),35,82,69),dark,2,1.3),grooves(R(23,105,42,6,3)),part(C(102,108,3.8),mint))
save('drive-removable-media',part(R(38,7,52,47,4),silver,2.1,2),grooves(R(46,17,11,13,2)+R(71,17,11,13,2),dark),shell(R(29,39,70,80,11)),part(L('M64 57V94 M64 81L50 71V65 M64 87L78 78V72',4)+P('M57 61L64 51L71 61Z')+C(50,65,4)+C(64,96,6)+R(74,65,8,8,1),milk,1,1.5))
save('drive-optical',part(ring(64,64,33.5,45),fog,4.2,2),part(P('M18 45A50 50 0 0 1 43 19L57 49L47 59Z'),'f2c7ca e8dfc7',.8,.2),part(P('M110 83A50 50 0 0 1 85 109L71 79L81 69Z'),'cbc2b7 b4adaa',.8,.2),part(ring(64,64,16,10),slate,2,1))
save('phone',shell(R(30,6,68,116,14),ash),satin(R(35,11,58,106,10),graphite,-1.7,0,.6,0),part(R(54,15,20,5,2.5),shadowGrey,-1,0),shine(R(53,109,22,3,1.5),pearl))
save('camera-photo',part(R(25,13,23,14,4),slate,3,2),part(R(46,9,47,23,7),smoke,4,2),plate(smoke,116,87,15,6,24),part(R(6,43,116,53,3),dark,-1.7,0),lens(68,68,35),badge(R(15,30,19,9,3),ivory),part(C(109,35,3.4),sun))


save('input-keyboard',shell(R(5,25,118,78,12),lip),
 saikot1(repeat(3,j=>repeat(7,i=>R(13+15*i,33+16*j,12,12,3)))+R(13,81,18,13,3)+R(97,81,18,13,3),'a9a8a6 858483'),
 saikot1(R(34,81,60,13,3),'d2d0cb b0aeac'))
save('input-mouse',satin(R(26,7,76,114,37),'858486 4b4b4d',3.3,1.2,.72,.24),
 grooves(R(62.5,8,3,49,1.5),graphite),part(R(56,24,16,29,8),ink,-2,0),saikot1(R(59,26,10,21,5),steel))
// Additional hardware for the Places sidebar and device notifier.
save('printer',part(R(28,10,72,48,4),milk),plate(slate,116,63,12,6,38),grooves(R(20,65,88,17,6)),part(C(104,51,4),mint),part(R(28,75,72,43,4),milk),shine(lines(40,84,[48,41,33],8,3),silver))

save('drive-harddisk-solidstate',plate(smoke,92,112,12),part(R(27,16,74,78,6),fog,3,1.5),part(at(gear(24,8),64,55),slate),shine(repeat(12,i=>R(30+5.8*i,104,4,11,.8)),sun))
save('media-flash',shell(P('M29 12Q29 7 34 7H83L102 27V114Q102 120 96 120H34Q28 120 28 114V55H32V44H29Z'),lip),
     saikot1(R(37,34,56,70,5)),part(lines(46,57,[38,38,26],10,4),graphite,-.8,0))
save('network-wired',shell(R(11,15,106,98,15),lip),part(P('M24 39H104V85H82V97H46V85H24Z'),shadowGrey,-2,0),saikot1(repeat(6,i=>R(33+11*i,40,6,20,1)),sand))
save('battery',part(R(46,6,36,13,3),silver),plate(slate,72,104,12,28,15),part(R(35,22,58,90,7),dark,-2,0),badge(R(35,46,58,66,6),mint),badge(P('M69 51L49 80H62L58 100L80 70H66Z'),milk))
// Limit the highlights of large device shells, keeping semantic LEDs and charge.
const neutralTones=new Map([[smoke,lip],[dark,graphite],[slate,ash],[silver,steel],[fog,'e4e3e1 acabaa'],[ink,shadowGrey],[black,'242426 151516'],['315874 202138','515151 212122'],['1f243e 101220','272728 101011'],['bcf0ff 6a9ba8','f5f2ee 9e9c98'],[plum,'b2aba0 77736f']])
for(const id of ['input-gaming','drive-harddisk','drive-harddisk-solidstate','drive-optical','drive-removable-media','camera-photo','input-keyboard','input-mouse','printer','battery']){
 models[id]=models[id].map(layer=>{
  if(layer.shadow!==undefined)return layer
  const tone=neutralTones.get(layer.a+' '+layer.c)??(layer.a+' '+layer.c)
  const bevel=Math.sign(layer.b)*Math.min(3,Math.abs(layer.b)*.74)
  return satin(layer.svg,tone,bevel,Math.min(layer.z,1.32),layer.power*.76,.23)
 })
}
// Neutral pages share the graphite of the system icons. Give actual
// format colours their own role so a blue-grey metal cannot leak into paper.
const fileGraphite='686868 3b3b3b', fileAsh='797979 464646', fileInk='515151 303030'
const fileSilver='e2e1df aeaeae', fileSteel='bdbdbb 838383'
const paper=P('M20 17Q20 7 30 7H76L108 38V111Q108 121 98 121H30Q20 121 20 111Z')
const fold=P('M76 7L108 38H85Q76 38 76 29Z')
function doc(name,col,logo='',tint=milk,decoration=[],lift=1.6){
 save(name,part(paper,col,4.3,2.1),part(fold,tint,2,2.5),decoration,logo&&part(at(logo,64,76,1.19),tint,1.65,lift))
}
const graph=R(-18,-1,9,20,2)+R(-5,-19,10,38,2)+R(9,-10,9,29,2)
const sheet=R(-21,-18,42,7,1)+repeat(3,j=>R(-21,-8+j*10,12,7,1)+R(-6,-8+j*10,27,7,1))
const text=lines(-20,-17,[40,34,40,26],10,5)
const pdf=L('M-16 21C-31 16 11 0 21 9Q30 18 15 13C2 8 -11 -23 -3 -23C7 -23 -4 13 -16 21Z',3.65)
const question=L('M-11 -12C-10 -25 12 -23 12 -11Q12 -4 5 -1Q0 1 0 7',6)+C(0,17,3.8)
const terminal=L('M-21 -12L-7 0L-21 12M-2 12H20',6)
doc('text-plain',ivory,'',fileSteel,[grooves(lines(34,49,[56,47,58,51,33],11,4),fileGraphite)])
doc('application-pdf',red,pdf)
doc('application-msword',fileAsh,R(-20,-19,27,7,1.8)+lines(-20,-5,[40,40,30],9,4))
doc('x-office-spreadsheet',green,sheet)
doc('x-office-presentation',tangerine,graph)
doc('image-x-generic','75c7b5 377661',mountain)
doc('video-x-generic',plum,play)
doc('audio-x-generic',rose,note)
doc('application-x-compressed-tar',sand,'',ivory,[part(R(46,8,22,82,1),cacao,-2,0),shine(repeat(10,i=>R(i%2?55:48,10+6*i,10,4,1)),milk),part(R(46,69,22,31,5),fileSilver,2.6,2),grooves(R(51,85,12,9,3),cacao)])
doc('application-x-executable',fileInk,gear(25,9))
doc('text-x-script',fileInk,code)
doc('text-x-ini',fileAsh,L('M-19 -9H19 M-19 9H19',4)+C(9,-9,6.6)+C(-8,9,6.6))
doc('application-octet-stream',fileGraphite,question)
doc('text-markdown',fileGraphite,L('M-22 12V-12L-11 0L0 -12V12M15 -12V9M7 3L15 12L23 3',4.7))
doc('application-json',cacao,L('M-8 -20Q-15 -20 -15 -10Q-14 0 -21 0Q-14 0 -15 10Q-15 20 -8 20M8 -20Q15 -20 15 -10Q14 0 21 0Q14 0 15 10Q15 20 8 20',5))
doc('application-x-shellscript',fileInk,terminal)
doc('application-x-desktop',fileGraphite,grid)
doc('application-x-cd-image',fileGraphite,ring(0,0,14,16))
doc('application-x-font-ttf',violet,L('M-18 -9V-17H18V-9M0 -16V18M-9 18H9',5.5))
doc('application-x-bittorrent',green,down)
doc('text-x-log',fileGraphite,text)
doc('model-x-generic',teal,L('M0 -22L20 -11V11L0 22L-20 11V-11ZM-20 -11L0 0L20 -11M0 0V22',3.5))
doc('application-epub+zip',teal,L('M0 -21L-22 1L0 22L21 1L13 -7L0 6L-5 1L7 -11Z',5))
doc('text-html',tangerine,code)
// Keep the two brand marks on the same graphite stock as the other executables.
const pythonHalf=P('M-14 -4V-15Q-14 -22 0 -22Q14 -22 14 -14V-4Q14 -1 9 -1H-14V7H-22V-4Z M-8 -16a2.1 2.1 0 1 0 .1 0')
const fileBrand=(path,tone)=>part(at(path,64,76,1.19),tone,1.65,1.6)
doc('application-x-python',fileInk,'',milk,[fileBrand(pythonHalf,'9ad2fb 549ddb'),fileBrand(rot(pythonHalf,180,0,0),'ffe08a e8b75b')])

doc('application-vnd.android.package-archive',green,robot)
doc('text-x-patch',fileAsh,L('M-20 -9H-4M4 10H20M12 2V18',5))
doc('application-pgp-encrypted',fileInk,lock)
doc('application-x-windows-executable',fileInk,'',milk,[fileBrand(P('M-22 -15L-4 -18V-2H-22ZM0 -18L22 -22V-2H0ZM-22 2H-4V18L-22 15ZM0 2H22V22L0 18Z'),'9adafc 4ca2e8')])

doc('application-x-appimage',violet,down)
doc('text-css','bd95c2 82548c',L('M-4 -21L-12 21M12 -21L4 21M-17 -8H20M-20 8H17',5.5))
doc('text-x-readme',fileSilver,L('M0 -3V17M-6 17H7M-6 -3H0',6)+C(0,-15,4),fileGraphite)
doc('application-x-trash',fileAsh,R(-13,-8,26,28,4)+R(-18,-16,36,5,2)+R(-5,-20,10,6,2))
doc('application-x-yaml',teal,L('M-15 -15L0 1L16 -15M0 1V18',6))
doc('application-x-sqlite3',fileGraphite,E(0,-13,19,7)+P('M-19 -7Q0 4 19 -7V3Q0 14 -19 3Z M-19 7Q0 18 19 7V17Q0 28 -19 17Z'))

// Desktop tools. Geometry follows the installed originals.
save('accessories-calculator',plate(dark,92,114,14),grooves(R(26,15,76,31,6),'d8d1bc aba792'),part(R(81,21,12,19,3),smoke,1,.3),part(R(84,24,6,13,1),'ccc5b3',0,0),part(R(26,52,22,25,5)+R(52,52,22,25,5)+R(26,82,22,25,5)+R(52,82,22,25,5),smoke,2.1,1.3),part(R(79,52,23,55,5),blue,2.3,1.6),shine(L('M31 64H43 M37 58V70 M57 64H69 M32 95H42 M58 90L68 100M68 90L58 100M85 76H96M85 82H96',2.8)+C(37,89.5,1.6)+C(37,100.5,1.6),snow))
save('utilities-system-monitor',plate(dark),part(P('M16 74C38 5 47 28 59 59C74 96 81 36 97 66L112 84V94Q112 112 94 112H34Q16 112 16 94Z'),mint,2.5,1.6),part(C(37,35,6.8)+C(88,61,6.8),snow,1.8,1.5))

save('btop',plate(dark),part(P('M35 21Q35 17 39 17H78L93 29V51L81 62L95 73V96L81 109H35Z M51 33V54H72L77 50V37L72 33Z M51 71V93H74L79 89V75L74 71Z'),'fc6650 a32c43',2.8,2))
save('hwinfo',plate('a1c17d 668451',108,108,11),part(R(18,18,92,92,9),blue,4,2),badge(ring(64,64,36,5)+C(64,45,5)+R(59,56,10,31,2),milk,1.7))
save('preferences-desktop-emoticons',part(C(64,64,56),sun,9,2.1),part(C(44,50,8)+C(84,50,8)+L('M38 74C50 99 78 99 90 74',6),cacao,-2,0))
save('org.cachyos.KernelManager',part(P('M13 16Q13 10 18 10H33V118H18Q13 118 13 112Z M35 54L81 10H111L81 40L68 33L52 51L66 59L66 70L52 78L68 95L81 87L112 118H81L35 74Z')+C(93,64,17),'51d49f 148667',3.3,2))
save('org.cachyos.scx-manager',part(rot(at(gear(55,14,8)),22.5),'b876ec 408ce3',4.5,2.2))
const cGlyph=P('M10 60L38 12H91L76 38H51L37 61L51 85H103L88 111H38Z')
save('cachy-update-blue',part(cGlyph,teal,3.8,2),part(C(89,86,30),denim,4,2.8),part(L('M75 85L85 95L105 75',7),milk,1.5,1.5))
save('filelight',part(ring(64,64,31,22),teal,3,2),part(L('M12 63A52 52 0 0 1 63 12M116 65A52 52 0 0 1 65 116',11),slate,3,1.5),part(L('M21 63A43 43 0 0 1 63 21M107 65A43 43 0 0 1 65 107',8),silver,2,1.2))
save('partitionmanager',plate(silver,100,114,10),part(R(23,15,82,84,12),milk,4,1.4),[mint,blue,violet,sun].map((c,i)=>part(rot(P('M64 56V23A33 33 0 0 0 31 56Z'),90*i,64,56),c,1.5,1.2)),part(C(64,56,10),slate,2.6,1),part(C(64,56,5),silver,2,1.2),grooves(R(24,105,80,10,3)),shine(R(32,107,41,6,1)+R(78,107,15,6,1),sun))
save('btrfs-assistant',part(at(gear(57,36,9)),'f7ad59 d56243',3.4,2),part(L('M42 64H61L73 44M61 64L73 84',5)+R(38,54,15,20,3)+R(71,32,15,21,3)+R(71,75,15,21,3),tangerine,1.8,1.4))
save('LimineSnapperSync',plate(graphite),part(L('M16 82V40H37L45 31H67V40H88M55 51H98M68 80H92V89H104M16 74V96H78',5)+C(90,40,5)+C(99,51,5)+C(105,89,5)+C(78,96,5),teal,1.8,1.6),part(ring(45,66,15,6)+L('M61 66H108',5)+C(108,66,5),ivory,1.7,1.6))
save('micro',part(C(64,64,56),'6264b1 343880',6,2),part(L('M51 34L34 101M46 59C38 90 70 82 80 46L83 34L75 65Q71 83 89 71',8),milk,2,2.2))
save('vkcube',part(P('M64 6L115 35V91L64 121L13 91V35Z'),red,4,2),part(P('M64 6L115 35L64 65L13 35Z'),'fb947e c4474d',1.7,.1),part(P('M64 65L115 35V91L64 121Z'),berry,1.6,.1),badge(P('M22 51L32 57L39 84L48 66L57 71L44 97L35 92Z'),ivory,1.1,2))
for(let n of ['qv4l2','qvidcap'])save(n,plate('c8b996 968666',110,94,12),part(R(17,26,94,70,7),ink,-3,0),part(R(22,31,84,60,6),n==='qv4l2'?denim:smoke,-1,0),n==='qv4l2'?lens(64,61,24):part(C(64,61,16),red,4,1.4),shine(C(96,104,2.5),mint))
// Kickoff categories have one shallow relief and a matte graphite base.
const cap=P('M-28 -8L0 -21L28 -8L0 5Z M-18 1L0 9L18 1V12Q0 24 -18 12Z')+L('M25 -7V11',3.3)
const flask=L('M-11 -22H10 M-7 -22V-6L-20 15Q-22 20 -16 20H16Q22 20 20 15L7 -6V-22M-10 3H10',4.4)
const paintbrush=P('M-16 7L10 -20Q24 -30 20 -14L-5 12Z M-9 16Q-12 9 -17 11Q-23 13 -24 22Q-7 24 -9 16')
const caseMark=L('M-10 -12V-17Q-10 -21 -6 -21H6Q10 -21 10 -17V-12',4)+R(-24,-12,48,13,3)+P('M-24 4H-4V9H4V4H24V16Q24 19 21 19H-21Q-24 19 -24 16Z')
const tiles={games:pad,all:grid,development:code,system:gear(23,9,6),internet:globe,office:caseMark,
 multimedia:note,graphics:paintbrush,accessories:marks.build,education:cap,science:flask,favorites:star,
 settings:controls,utilities:carton,other:dots(-15,0,3,15,4.7)}
for(const [n,g] of Object.entries(tiles)){
 save('applications-'+n,shell(R(8,8,112,112,25)),saikot1(at(g,64,64,1.63),n==='favorites'?sun:pearl))
}
// Native drawings own their catalogue entries. Linux and scanned originals
// keep all upstream metadata and aliases while using an optical rendition.
for(const key of ['audio-headphones','audio-headset','audio-speakers','drive-harddisk-encrypted',
 'kwrite','org.pulseaudio.pavucontrol','text-calendar','text-x-preview','designer','linguist','qdbusviewer','assistant']){
 save(key,paired[key])
}
if(process.argv.includes('--daylight')){
 console.log(JSON.stringify(series(true)))
}else if(process.argv.includes('--optical')){
 const variants=optical({models,R,C,E,P,L,G,at,rot,repeat,satin,pearl,lip,graphite,steel})
 for(const [key,drawing] of Object.entries(paired)){
   if(models[key])continue
   const target=key.endsWith('.small')?key:key+'.optical'
   if(variants[target])throw Error('Two optical masters for '+target)
   variants[target]=drawing
 }
 console.log(JSON.stringify(variants))
}else console.log(JSON.stringify(models))
