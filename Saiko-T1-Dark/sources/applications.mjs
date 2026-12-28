// Application masters shared by the Saiko T1 pair and Liquid Glass.
// Geometry stays in a 128-unit viewport. The compact drawing is used through
// 32 px. Keep specular reflections on the carrier and off narrow ink strokes.
import {paths} from './optical.mjs'

export function applications({light,art,r,c,e,p,l,g,rep,rot,ring,gear,part}){
 const ice='fcfdff d8e1e6',smoke='525b62 22292f',glassInk='bcc4c9 646b73'
 const white='ffffff e9e9eb',black='414349 202125',metal='bdc0c4 73777e'
 const paper=light?'ffffff d8d9dc':'f6f7fa c7cbd0'
 const base=light?'fcfcfc dadbde':'50545b 292c32',ink=light?black:white
 const red='fa7467 d53b41',green='8ed868 388e43',blue='59b7fc 246bd0'
 const teal=light?'31ac9e 096965':'6adfd0 13998d'
 const body=light?'9ca0a6 575c65':'c2c7d0 797e87'
 const lens=(svg,tone,glass,width,power,alpha,b,z,shade)=>({
   ...part(svg,tone,b,z,shade,light?.55:.71),
   lens:{tones:glass,alpha,width,power,shadow:shade}
 })
 const face=(svg,tone=base,glass=tone===base?smoke:tone,alpha=.84)=>
   lens(svg,tone,glass,5.6,.83,alpha,3.8,1.65,.20)
 const mark=(svg,tone=ink,glass=tone===ink?ice:tone,b=1.6)=>
   lens(svg,tone,glass,b*1.25,.48,.96,b,1.10,.23)
 const print=(svg,tone=ink,glass=tone===ink?ice:tone)=>
   lens(svg,tone,glass,1.1,.22,.98,.85,.45,.10)
 const tile=(tone=base,glass=tone===base?smoke:tone)=>face(r(7,7,114,114,26),tone,glass,.79)
 const pair=(name,draw)=>{
   for(const small of [false,true])art(name+(small?'.small':''),...draw(small))
 }

 // The two uprights and crossbar stay connected at menu sizes. The last
 // meter segment keeps the original red overload indicator.
 pair('htop',s=>{
   const dx=s?19:13,w=s?15:10
   const bars=rep(s?2:3,i=>r(20+i*dx,24,w,80,3))+r(20,55,79,18,3)
   const left=rep(s?1:2,i=>r(s?74:72+13*i,24,w,80,3))
   return [tile('394047 1d252b','333f47 13212b'),
     mark(bars+left,'9fe884 47c273'),mark(r(108-w,24,w,80,3),'ff8974 ec514f')]
 })
 pair('ktorrent',s=>[
   face(p('M43 10Q43 7 47 7H81Q85 7 85 10V64L64 88L43 64Z'),'79c9ff 3281e0'),
   mark(s?c(22,51,7.4)+c(103,46,8.2):c(18,49,6)+c(32,34,4)+c(103,45,7)+c(115,34,3.2),'68dcff 1e9ce8'),
   face(p('M10 62Q21 60 33 67Q46 74 61 64Q74 55 87 62Q100 69 117 61Q123 60 119 66L69 118Q64 123 59 118L9 67Q5 62 10 62Z'),'30b4ff 1453bd'),
   print(l('M16 65Q25 65 34 70Q47 77 62 67Q74 59 87 65Q100 72 112 66',s?7:4.2),'a9edff 66d6ff')
 ])
 const zipX=g(p(paths('xarchiver').byId.path4631),'translate(3 1) scale(2.46)')
 pair('xarchiver',s=>[
   tile(),mark(r(34,8,7,112,3),'7b7f85 55595f'),
   mark(rep(s?4:6,i=>r(i%2?33:22,16+i*(s?25:17),21,s?18:12,3)),ink,ice),
   mark(g(zipX,'translate(25 8) scale(.74)'),'ffca69 f18429')
 ])
 // One highlighted menu item, one pen. Its sole coloured layer remains
 // eligible for the wallpaper accent in all three renderers.
 pair('kmenuedit',s=>[
   face(r(10,14,94,100,17)),print(r(24,33,45,s?9:7,3.5)+r(24,86,30,s?9:7,3.5)),
   mark(r(19,52,68,23,7),teal,'72e7d8 10ab9f'),
   mark(rot(p('M80 21Q80 13 88 13H95Q103 13 103 21V93L92 112L80 93Z'),31,92,62),
        light?'74777d 24282d':'fcfcff bbbec6',ice,2),
   print(rot(r(80,29,23,6,1)+p('M86 102H98L92 113Z'),31,92,62),light?white:black,black)
 ])
 pair('kompare',s=>[
   tile(),print(r(23,25,35,10,4)+r(23,43,23,7,3),'6ebeff 2983e4'),
   print(r(70,25,35,10,4)+r(70,43,24,7,3),'67d6bb 1da886'),
   !s&&print(r(23,56,31,5,2)+r(70,56,31,5,2),metal),
   mark(p('M20 78H40V68L60 86L40 104V94H20Z'),'5cdbc0 10997f'),
   mark(p('M108 78H88V68L68 86L88 104V94H108Z'),'6abaff 2e77cd')
 ])
 pair('sheets',s=>[
   face(r(11,10,106,108,19),paper,'dce7e9 849297'),
   mark(r(26,42,18,30,4)+r(55,23,18,49,4)+r(84,34,18,38,4),'3fd6b3 058b73'),
   print(l('M24 64L43 53L64 58L99 30',s?8:6),'ffb334 e56a21'),
   print(r(26,85,32,12,3)+r(67,85,35,12,3),'929aa2 545d68')])
 pair('kmplot',s=>[
   tile(),print(l('M37 24V104M21 88H105',s?8:5),body,metal),
   mark(l('M23 102C42 37 81 93 105 24',s?11:8),light?'3f96e6 1651a4':'92d5ff 529cff','94d5ff 5aaaff'),
   !s&&print(g(p('M50 55L54 37H50L51 32H55C57 23 62 21 70 24L69 29Q63 27 62 32H68L67 37H61L57 55ZM67 53L76 43L71 34H78L81 40L86 34H93L84 44L89 53H82L79 47L74 53Z'),'translate(6 7) scale(.8)'))])
 pair('kwave',s=>[
   mark(p('M28 12H49L39 57L82 12H105L53 63L81 116H57L36 70L26 116H6Z'),ink,glassInk,2.1),
   mark(l('M63 63H69L76 46L86 83L98 35L107 63H117',s?10:8),
     light?'84cf55 377f28':'aeed72 61b039','92dd56 479a31')])
 pair('rocs',s=>{
   const dots=s?[[21,41],[79,21],[107,92],[42,106],[58,63]]:[[18,41],[63,16],[109,39],[99,101],[34,106],[62,63]]
   const edge=s?'M21 41L79 21L58 63L107 92L42 106L58 63Z':'M18 41L63 16L109 39L99 101L62 63L34 106L18 41L62 63L109 39M63 16L62 63'
   return [print(l(edge,s?10:7),light?'78828c 444951':'e0e5e9 999fab',glassInk),
     ...dots.map(([x,y],i)=>mark(c(x,y,s?15:12.5),i===dots.length-1||i===2?green:'7082ff 3846c9'))]
 })
 // Use the distributed logo paths directly, including holes and disconnected
 // parts. A neutral midtone in the glass itself works over both panel tones.
 const brand=light?'52545a 202126':'ffffff e4e6ea'
 const logo=(key)=>paths(key).all
 const src24=(shape,scale=4.75,x=12,y=12)=>g(shape,'translate(64 64) scale('+scale+') translate(-'+x+' -'+y+')')
 const free=(svg,tone=brand,glass=glassInk,b=2.2)=>lens(svg,tone,glass,b>=2.2?4.1:b,b>=2.2?.74:.46,.94,b*.86,1.15,.18)
 const bold=(d,w)=>'<path d="'+d+'" stroke="black" stroke-width="'+w+'" stroke-linejoin="round" fill-rule="evenodd"/>'
 const lm=logo('lmstudio')
 pair('lmstudio',s=>{
   // The translucent tails are part of the mark. On a white desktop they
   // use lilac rather than black. Keep six individually separated rows.
   const rows=(widths)=>widths.map((w,i)=>r(9+[7,29,11,0,11,44][i],13+18*i,w,12,6)).join('')
   return [print(s?rows([77,80,78,78,78,65]):src24(p(lm[0])),
     light?'d8d0fc b0a5ea':'61558f 403766','7c6bb0 504680'),
    mark(s?rows([57,60,55,61,57,47]):src24(p(lm[1])),light?'9472f7 613fc2':'b59aff 8460f8')]
 })
 const mj=logo('midjourney')[0]
 pair('midjourney',s=>[free(s?
   l('M22 75Q45 50 32 13Q63 38 73 75ZM61 25Q91 44 105 74H88',8)+
   p('M11 85H119L95 104H36Z')+l('M14 112Q25 103 39 111T64 111T89 111T114 111',7.5):
   src24(bold(mj,.19),4.66),brand,glassInk,1.25)])
 for(const key of ['windsurf','grok','openwebui','suno','cline','githubcopilot','notebooklm']){
   const paths24=logo(key)
   const fine=key==='grok'||key==='notebooklm'||key==='githubcopilot'
   pair(key,s=>[free(src24(paths24.map(d=>s&&fine?bold(d,.18):p(d)).join(''),s?4.84:4.75),
     brand,glassInk,fine?1.5:2.6)])
 }
 const kimi=logo('kimi')
 pair('kimi',s=>[free(src24(p(kimi[1]),5.36,13.4,10.05)),free(src24(s?c(21.65,2.2,2.32):p(kimi[0]),5.36,13.4,10.05),'359eff 1073ee','359eff 1073ee')])
 const cursor=logo('cursor')[0]
 pair('cursor',s=>[
   free(src24(p(cursor),s?4.88:4.75),brand,'9caab5 53616c'),
   print(src24(p('M2.5 5.85L12 .38L21.5 5.85Z'),s?4.88:4.75),light?'767981 4b4d51':'ffffff f8f9ff','c4cdd5 83909b')
 ])
 const unreal=logo('unreal-engine')[0]
 pair('unreal-engine',s=>[
   face(c(64,64,56),light?paper:'41444b 17181d','4c545f 161f29',.85),
   mark(g(p(unreal),'translate(64 63) scale('+(s?1.1:1.04)+') translate(-63.45 -64.2)'),ink,ice)])
 pair('gnome-control-center',s=>[
   face(gear(64,64,43,18,s?8:10),body,'a8b5bd 596471'),
   mark(ring(64,64,31,s?12:10),light?'66696d 34383d':white,'d9e3ea 9eacb4')])
 pair('gnome-boxes',s=>{
   const width=s?9:6.5
   const frameLines=l('M18 18H110V110H18ZM43 43H85V85H43ZM18 18L43 43M110 18L85 43M110 110L85 85M18 110L43 85',width)
   const hubs=(a,radius)=>[a,128-a].map(x=>c(x,a,radius)+c(x,128-a,radius)).join('')
   return [print(frameLines,body,glassInk),mark(hubs(18,s?11:10)+hubs(43,s?7:7.7),
      light?'979aa0 52565b':white,'bec7ce 758491')]
 })
 pair('mail-client',s=>[
   face(r(6,22,116,84,14),light?'d7dade 959aa0':'e9ebee acb2ba','afbdc6 5e6a76'),
   print(l('M12 41L56 73Q64 79 72 73L116 41',s?10:7),light?'73777d 4d5258':'979ba0 73787f','5b666f 303945'),
   mark(p('M6 38V36Q6 22 20 22H108Q122 22 122 36V38L71 72Q64 77 57 72Z'),white,'f9fbfd c3cdd5',2.2)])
 pair('perplexity',s=>[free(s?
   l('M64 10V118M64 43L30 11V43M64 43L98 11V43M30 81H14V43H114V81H98M64 43L30 74V116L64 86L98 116V74Z',7.4):
   src24(bold(logo('perplexity')[0],.1)),light?'1db3c7 057988':'41d2dc 099bad','23becd 077f90',1.05)])
 const poe=logo('poe')
 pair('poe',s=>[
   free(src24(p(poe[0])+p(poe[1]),4.75,12,12.85),brand,glassInk,1.5),
   print(src24(s?bold(poe[2],.24):p(poe[2]),4.75,12,12.85),'46a6f7 8364ff'),
   print(src24(s?bold(poe[3],.24):p(poe[3]),4.75,12,12.85),'ff44d3 cf4bff')])
 const halo=logo('steam_icon_976730')[0]
 const haloTone=light?'8091a6 425672':'dce8f6 8a9cb4'
 pair('steam_icon_976730',s=>[
   free(g(s?bold(halo,1.6):p(halo),'translate(2 5) scale(1.21)'),haloTone,'98aabd 516479'),
   free(c(56.5,65.5,s?9:7.8),haloTone,'94a6b8 526477')])
 // Tools and viewers. Keep the principal object large and reserve the fine
 // secondary engraving, key legends or stitching for full-size launchers.
 pair('thunar',s=>[
   face(r(47,47,34,73,9),'c28240 88441b'),
   mark(l('M46 96L82 81',s?14:11)+(s?'':l('M46 78L79 65',9)),'f58051 b63d21'),
   face(r(7,12,114,58,12),'c0c3c7 75777d','c4ced4 697884'),
   print(l('M64 24L46 55H82Z',s?7:4.8)+(s?'':l('M42 37H30C15 37 23 54 34 48M86 37H98C113 37 105 54 94 48',4.4)),white,ice)])
 pair('losslesscut',s=>{
   const stripes=(flip)=>rep(s?2:3,i=>p('M'+(s?40+30*i:36+22*i)+' 0h'+(s?12:9)+'l'+(flip?'-9':'9')+' 13h-'+(s?12:9)+'Z'))
   const up=svg=>rot(svg,-15,27,54)
   return [face(c(64,64,57),'52dfe1 068eac'),
     mark(r(26,49,76,48,7),black,black),print(g(stripes(true),'translate(0 50)'),white,ice),
     mark(up(r(26,35,76,13,3)),black,black),print(up(g(stripes(false),'translate(0 35)')),white,ice),
     print(s?r(40,76,48,6,3):l('M38 74H90M38 85H63',4),'f0c275 c99645') ]
 })
 pair('evince',s=>[
   face(r(18,9,92,110,15),paper,'e6e9ed 9da9b2'),
   print(r(31,25,48,6,3)+(s?'':r(31,40,26,6,3)),'939599 717378'),
   mark(r(71,35,46,34,6),'fc8065 d74039'),print(l('M79 60C110 46 100 39 91 47Q80 60 108 57',s?5:3.3),white,ice),
   mark(l('M46 86Q53 81 60 86M15 82H8M91 82H98',s?8:6)+
     rep(2,i=>g(p('M0 5Q0 0 6 0H30Q36 0 36 6V16Q36 31 18 31Q0 31 0 16Z M7 7V16Q7 24 18 24Q29 24 29 16V7Z'),'translate('+(11+48*i)+' 73)')),'455d85 152334')])
 pair('ktouch',s=>[
   ...[12,49,86].map((x,i)=>face(r(x,57,31,37,7),i===1?'ff8878 d43544':light?'dbdee3 a6aab0':paper,i===1?'ff8673 bc3645':'bbc7ce 77878e')),
   !s&&print(l('M55 68L60 83L64 74L69 83L74 68',3.3),white,ice),
   mark(p('M55 11H74V30H87L64 53L41 30H55Z'),green),
   ...[31,68].map(x=>!s&&mark(r(x,97,30,19,5),body,glassInk))].map(o=>s&&o?{...o,svg:g(o.svg,'translate(-9 2) scale(1.14)')}:o))
 pair('umbrello',s=>[
   face(r(14,11,101,93,15),'ffdc85 e6a442'),
   print(l('M64 28V81Q64 96 49 90L47 86',s?9:6.5),'973331 652633'),
   mark(p('M25 67Q29 34 64 34Q99 34 103 67Q90 57 77 67Q64 57 51 67Q38 57 25 67Z'),'f16658 bc2732'),
   !s&&mark(l('M24 102V113H91M81 105L91 113L81 121',6),'df5146 a73139')])
 pair('step',s=>{
   const balls=s?[[28,89],[55,89],[107,70]]:[[23,88],[45,88],[67,88],[111,72]]
   return [mark(l('M12 108V20H92V108',s?9:7),body,glassInk),
     print(l(balls.map(([x,y],i)=>'M'+(i===balls.length-1?(s?78:85):x)+' 22L'+x+' '+y).join(''),s?6.8:4.6),light?'747984 3e434e':'e6ebef aeb8c2',glassInk),
     ...balls.map(([x,y])=>mark(c(x,y,s?13:10.4),light?'afb6bd 636c78':'edf1f3 8795a3','b7c8d1 617481',3.6)),
     face(r(6,103,103,13,4),'daa774 8f5c2d') ]
 })
 pair('sweeper',s=>{
   return [0,120,240].flatMap(a=>[
     mark(rot(p('M44 22L31 44L51 56L64 33L76 14H57Q49 14 44 22Z'),a,64,68),red),
     mark(rot(p(s?'M57 14H78Q85 14 88 20L98 37L108 31L98 64L65 55L76 49Z':
       'M57 14H76Q83 14 87 20L98 38L108 32L99 63L68 55L78 49Z'),a,64,68),
       light?'60636b 30323a':'bdc2c9 797e88',glassInk)]
   )
 })
 const mountain=paths('inkscape').byId
 pair('inkscape',s=>[
   face(p(s?mountain.outline1.split(' M ')[0]:mountain.outline1),
      light?'54565d 18191c':'83868e 494e57','949ba4 424953'),
   mark(p(s?'M36 42L57 16Q63 10 70 16L90 39L72 33L62 46L55 31L49 42Z':mountain['icecap-7']),white,ice)])
 pair('kxstitch',s=>[
   tile(light?'f6f7fa c8c9cd':'999ca4 555960','a6afb8 5a656e'),
   print(rep(3,i=>rep(3,j=>r(20+33*i,20+33*j,21,21,5))),light?'c1c3c8 898c91':'595961 38393e','626a75 38424e'),
   mark(l('M30 30L98 98',s?16:13),'dd3b34 b31722'),mark(l('M30 98L98 30',s?16:13),'ff7164 d5212c')])
 for(const root of [false,true]){
   const color=root?red:blue
   pair('krusader_'+(root?'root':'user'),s=>[
     face(r(7,14,114,100,16),base,smoke),
     print(r(21,27,86,s?9:7,3),color),
     print(r(61,46,6,55,3),body,metal),
     mark(rep(2,i=>g(p('M0 3Q0 0 3 0H12L18 6H29Q33 6 33 10V25Q33 28 29 28H4Q0 28 0 24Z'),'translate('+(18+59*i)+' '+(s?59:51)+')')),color),
     !s&&print(r(18,88,26,6,3)+r(77,88,26,6,3),body,metal)])
 }
 pair('kstars',s=>{
   const tube=svg=>rot(svg,30,64,49)
   return [mark(l('M64 60V112M38 114L64 68L90 114',s?10:7),body,glassInk),
     mark(tube(r(87,41,34,16,5)),body,glassInk),
     face(tube(r(16,30,80,38,7)),light?'636872 20232c':'a2aab5 565f6d','94a1b0 4c5868'),
     mark(tube(r(67,29,9,40,3)),white,ice),
     mark(tube(e(19,49,12,22)),body,metal),
     mark(tube(e(17,49,8,17)),'eaf8fd 66acd9','effaff 5a9ed7')]
 })
 pair('ksirk',s=>[
   mark(l('M48 66L94 91H111',s?16:13),'d89a50 885229'),
   face(rot(r(10,36,90,35,15),12,51,55),body,'a0adb9 596676'),
   mark(rot(r(8,33,13,42,4),12,51,55),light?black:'b9bdc6 707580',glassInk),
   face(c(49,77,26),'e1ad62 a36a2d'),mark(c(49,77,17),'896039 573518'),
   !s&&print(l('M49 61V93M33 77H65',4),'dba961 9d652f'),mark(c(49,77,7),'ffda85 d18e45'),mark(c(104,104,11),body,glassInk)])
 pair('ardour',s=>[face(p(s?'M64 8L121 115H92V95H81V115H70V75H58V115H47V87H36V115H7Z':
   'M64 8L121 115H96V102H89V115H82V94H75V115H68V85H61V115H54V77H47V115H40V99H33V115H7Z'),'ef5c49 c43125')])
 pair('kteatime',s=>[
   mark(l('M80 34H97C125 34 113 68 85 68',s?11:8),body,metal),
   face(e(58,91,52,13),body,'aabac7 677886'),
   face(p('M13 34H93Q91 91 53 91Q15 91 13 34Z'),light?'e6e7ea a6aab0':white,'eef3f8 9ba8b5'),
   mark(e(53,34,40,13),white,ice),mark(e(53,35,34,9),'ffaa46 b95815'),
   face(c(93,83,27),light?'777b85 333a45':'616772 222833','566270 1d252e'),
   print(l('M93 66V83L105 90',s?8:6),white,ice)])
 pair('gnome-firmware',s=>[
   tile('56c589 147856'),
   mark(rep(s?2:3,i=>{
     const x=s?44+i*31:39+i*21
     return r(x,16,9,96,3)+r(16,x,96,9,3)
   }),'ffe499 d79a3d'),
   face(r(32,32,64,64,11),'4f555e 262930','464c57 1e252d',.94),
   print(c(49,49,s?7:5.5),white,ice)])
 const jupyter=logo('jupyterlab')[1]
 pair('jupyterlab',s=>[
   face(c(64,64,57),base,smoke,.80),
   mark(g(p(jupyter),'translate(64 64) scale('+(s?'3.25 2.45':'3.08 2.37')+') translate(-50.66 -28.42)'),'ff983f e9560d'),
   print(c(28,38,5.4)+c(95,29,6.8)+c(36,100,7.6),light?'797d81 414246':'e4e6ed a6acb5',ice)])
 pair('kronometer',s=>[
   mark(r(51,5,26,13,4)+rot(r(49,6,30,10,3),-48,64,68)+rot(r(49,6,30,10,3),48,64,68),body,glassInk),
   face(c(64,68,52),'465565 182532','394854 112331'),
   print(ring(64,68,39,s?7:5),'647784 4a5967'),
   mark(l('M64 29A39 39 0 1 1 30 87',s?9:7),'55daca 2db684'),
   !s&&print(rep(4,i=>rot(r(62,33,4,8,2),90*i,64,68)),white,ice),
   mark(l('M64 68L83 47',s?9:6)+c(64,68,s?8:6),white,ice)])
 pair('gnome-sudoku',s=>[
   tile(paper,'d8dee5 979fa8'),print(l('M45 15V113M83 15V113M15 45H113M15 83H113',s?5:3.3),'919aa5 657380'),
   !s&&print(l('M24 25L30 21V36M93 25Q93 19 101 21Q108 23 95 36H105M31 105V89L20 100H35',4),black,black),
   mark(r(s?35:42,s?35:42,s?58:44,s?58:44,9),blue),
   print(l(s?'M49 47H79L58 81':'M54 52H74L60 76',s?9:6),white,ice)])
 pair('kpat',s=>[
   face(rot(r(53,25,65,87,9),8,84,66),paper,'f1f5f9 a9b2b8'),
   mark(p('M94 44L110 66L94 88L78 66Z'),red),
   face(rot(r(12,15,62,90,8),-8,43,60),'c684e4 863ab9'),
   print(rot(s?p('M43 32L62 60L43 88L24 60Z'):rep(2,i=>rep(3,j=>g(p('M0 -11L9 0L0 11L-9 0Z'),'translate('+(31+24*i)+' '+(34+26*j)+')'))),-8,43,60),'ffe9ff d6b2ed')])
 pair('khangman',s=>[
   face(rot(r(13,11,84,106,11),-6),paper,'d9e3eb 9fabb3'),
   print(rot(ring(48,43,12,s?7.5:5.5)+l('M48 56V76M30 61L48 67L66 61M34 94L48 76L62 94',s?8:6),-6),'477bbc 224f88'),
   mark(rot(p('M85 17Q85 12 90 12H100Q105 12 105 17V92L95 110L85 92Z'),28,95,60),black,'464e59 1d2329'),
   print(rot(r(85,27,20,7)+p('M85 91H105L95 109Z'),28,95,60),'ffce78 d98d35')])
}
