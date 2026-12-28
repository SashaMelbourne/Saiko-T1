// Widget Explorer at 128 logical px. Shapes use the same material renderer
// as the device, application and folder drawings in both icon themes.
const light=process.argv.includes('--light'), drawings={}
const body=light?'fcfcfc d7d7d7':'5b5b5e 303033'
const ivory=light?'fdfdfd dadada':'fffcf6 ddd9d4', graphite=light?'535353 292929':'555354 2b292a'
const ink=light?'323232 191919':'333234 18181a'
const metal=light?'c3c3c3 898989':'a6a4a4 646264', surface=light?'d9d9d9 a4a4a4':'777577 4d4b4d'
const mark=light?graphite:ivory
const jade=light?'39aa9e 076861':'86e7d9 35b9ae', enamel='5cc9bf 16867e', glass=light?'484848 202020':'484749 201f21'
const gold='ffd781 d68b39',paper=light?'ffffff e5e5e5':'fcf5e6 d5cab8'
const r=(x,y,w,h,t=0)=>'<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+t+'"/>'
const c=(x,y,t)=>'<circle cx="'+x+'" cy="'+y+'" r="'+t+'"/>'
const p=d=>'<path fill-rule="evenodd" d="'+d+'"/>'
const l=(d,w=6)=>'<path d="'+d+'" stroke="black" stroke-width="'+w+'" stroke-linecap="round" stroke-linejoin="round" fill="none"/>'
const g=(a,t)=>'<g transform="'+t+'">'+a+'</g>'
const rep=(n,fn)=>Array.from({length:n},(_,i)=>fn(i)).join('')
const rot=(a,angle)=>g(a,'rotate('+angle+' 64 64)')
const part=(svg,col=mark,b=1.6,z=1.05,shade=light?.11:.28,power=light?.58:.76)=>{
 const [a,d=a]=col.split(' ')
 return {svg,a,c:d,b,z,power,shadow:shade}
}
const shell=(svg,col=body)=>part(svg,col,3.8,light?1.95:2.1,light?.16:.23,light?.49:.78)
const etch=(svg,col=mark)=>part(svg,col,-1.2,0,0,.59)
const cap=(svg,col=jade)=>part(svg,col,2.1,1.25)
const tile=(radius=24)=>shell(r(8,8,112,112,radius))
const disc=()=>shell(c(64,64,56))
const box=()=>shell(r(6,16,116,96,16))
const ticks=(count=12,outer=48,h=8,w=4)=>rep(count,i=>rot(r(64-w/2,64-outer,w,h,w/2),i*360/count))
const art=(id,...parts)=>{drawings[id]=parts}
const bars=(x,y,lengths,h=6,space=14)=>lengths.map((w,i)=>r(x,y+i*space,w,h,h/2)).join('')
const arrow=p('M30 33L60 64L30 95H49L79 64L49 33Z')
const pinwheel=arrow+c(83,38,7)+c(93,64,5.5)+c(83,90,7)
const clearBody=light?'dadadc acacaf':'828285 535355'
const windowFrame=()=>[shell(r(6,16,116,96,16),clearBody),etch(r(14,24,100,80,10),glass)]
const lcd=(code,x,y,width,height,spacing)=>{
 const strings=['abcdef','bc','abged','abgcd','fgbc','afgcd','afgecd','abc','abcdefg','abcdfg']
 const m=height/2,w=width
 const segments={a:[3,0,w-3,0],b:[w,4,w,m-4],c:[w,m+4,w,height-4],d:[3,height,w-3,height],
  e:[0,m+4,0,height-4],f:[0,4,0,m-4],g:[3,m,w-3,m]}
 return [...code].map(char=>{
   const start=x
   if(char===':'){x+=spacing+4;return c(start+2,y+m-9,3.2)+c(start+2,y+m+9,3.2)}
   x+=w+spacing
   return [...strings[Number(char)]].map(seg=>{const [a,b,u,v]=segments[seg];return l('M'+(start+a)+' '+(y+b)+'L'+(start+u)+' '+(y+v),4.6)}).join('')
 }).join('')
}
// Clocks and calendar
art('analogclock',disc(),etch(ticks()),part(l('M46 47L64 64L88 39',6.5)),cap(l('M64 61L64 97',3)+c(64,64,5.2)))
art('digitalclock',shell(r(5,22,118,84,17)),etch(r(12,30,104,68,11),glass),
 part(lcd('12:34',22,45,15,38,6),light?'82e3d3 5fcbbb':jade,1,.6))
const dots=on=>rep(4,j=>rep(4,i=>Boolean([1,2,3,4][i]&(8>>j))===on?c(29.5+i*23,29.5+j*23,7.3):''))
art('binaryclock',tile(),etch(dots(false),surface),cap(dots(true)))
art('fuzzyclock',shell(p('M23 15H105Q121 15 121 32V80Q121 97 104 97H62L34 115V97H23Q7 97 7 80V32Q7 15 23 15Z')),
 part(l('M23 57Q31 45 39 55T55 53',5),jade),part(c(84,56,25),surface),part(l('M84 38V56L97 62',5),mark))
art('timer',part(r(54,4,20,16,5)+g(r(91,16,15,15,4),'rotate(35 98 23)'),metal),
 shell(c(64,69,52)),etch(c(64,69,43),light?ivory:glass),cap(p('M64 69V30A39 39 0 0 1 98 88Z')),
 part(l('M64 69L92 85',4)+c(64,69,5),mark))
art('calendar',shell(r(9,14,110,105,19)),cap(p('M9 46V33Q9 14 28 14H100Q119 14 119 33V46Z')),
 part(r(31,7,10,23,5)+r(87,7,10,23,5),mark),
 part(p('M34 65L46 55H55V104H45V67L39 72Z M64 55H98V64L79 104H68L88 64H64Z')))
// Monitoring instruments
const pins=rep(4,i=>rot(rep(5,j=>r(31+j*15,6,6,15,2)),90*i))
const chip=[part(pins,metal),shell(r(17,17,94,94,13)),etch(r(28,28,72,72,9),surface)]
art('systemmonitor.cpu',...chip,part(r(36,36,56,56,6),jade),etch(c(43,43,3.5),ink))
art('systemmonitor.cpucore',...chip,part(r(37,37,24,24,3)+r(37,67,24,24,3)+r(67,67,24,24,3)),cap(r(67,37,24,24,3)))
const drive=[shell(r(16,7,96,114,15)),etch(c(64,54,38),surface),part(c(64,54,33),metal),part(c(64,54,13),body),part(c(64,54,5),mark)]
art('systemmonitor.diskactivity',...drive,part(l('M64 54L92 83',8)+c(92,83,8),mark),cap(r(27,100,38,7,3.5)+c(95,104,4)))
art('systemmonitor.diskusage',...drive,etch(r(26,99,76,10,5),surface),cap(r(26,99,46,10,5)))
art('systemmonitor.memory',shell(r(5,22,118,83,11)),part(rep(4,i=>r(14+26*i,35,22,43,4)),mark),
 part(rep(11,i=>r(16+i*9,88,6,16,2)),jade))
const up=p('M23 54L44 30L65 54H51V98H37V54Z')
art('systemmonitor.net',tile(),part(up),cap(rot(up,180)))
art('diskquota',disc(),etch(c(64,64,44),surface),cap(p('M64 64V20A44 44 0 1 1 20 64Z')),part(c(64,64,24),body))
art('org.saiko.temps',shell(r(36,6,56,115,28)),etch(r(54,18,20,70,10)+c(64,91,19),surface),
 cap(r(59,44,10,44,5)+c(64,91,14)),part(bars(78,30,[8,5,8,5],3,10)))
// Launchers, desktop and tasks
art('kickoff',tile(),cap(pinwheel))
art('kicker',box(),etch(r(16,26,26,76,7),jade),part(bars(52,36,[52,40,52,30],7,16)))
art('kickerdash',tile(),part(rep(9,i=>i===4?'':r(25+i%3*28,25+Math.floor(i/3)*28,22,22,5))),cap(r(53,53,22,22,5)))
art('quicklaunch',shell(r(5,29,118,70,17)),part(r(15,48,28,28,7)+r(85,48,28,28,7)),cap(c(64,62,15)),part(c(64,87,3.2)))
art('org.saiko.trayicons',box(),part(l('M22 63L31 54L40 63',5)+r(53,51,19,19,4)),cap(c(97,60,11)),etch(r(21,83,86,5,2.5),surface))
art('appmenu',box(),part(bars(24,38,[80,80,52],8,22)),cap(p('M88 82H106L97 92Z')))
art('pager',box(),etch(r(68,26,43,34,5)+r(17,68,43,34,5)+r(68,68,43,34,5),surface),cap(r(17,26,43,34,5)))
art('activitypager',shell(r(8,11,91,79,10),surface),shell(r(19,24,92,79,10)),shell(r(32,38,89,78,10)),cap(r(40,47,73,11,3)),part(bars(42,72,[55,38])))
art('icontasks',...windowFrame(),part(r(23,67,21,21,5)+r(85,67,21,21,5),ivory),cap(c(64,77,11)),part(c(64,96,2.5),ivory))
art('taskmanager',...windowFrame(),part(r(22,39,50,33,5)+r(22,82,39,10,4),ivory),cap(r(54,47,51,28,4)+r(68,82,37,10,4)))
art('windowlist',box(),part(bars(47,32,[55,43,55],7,27)),cap(rep(3,i=>r(19,28+i*27,15,15,3))))
art('minimizeall',...windowFrame(),part(l('M64 35V77 M42 56L64 78L86 56',8),ivory),cap(r(32,88,64,6,3)))
art('grouping',shell(r(9,12,76,73,13),surface),shell(r(43,44,76,73,13)),part(r(21,24,52,9,3)),cap(r(55,56,52,9,3)))
art('activitybar',shell(r(6,31,116,66,14)),part(c(31,64,12)+c(97,64,12)),cap(c(64,64,13)))
art('showActivityManager',tile(),part(c(43,43,17)+c(43,85,17)+c(85,85,17)),cap(r(68,26,34,34,7)))
art('systemtray',shell(r(6,26,116,76,16)),part(r(17,40,24,23,5)+r(52,40,24,23,5)+r(87,40,24,23,5)),
 cap(l('M51 88L64 76L77 88',6)))
// Controls and connections
art('bluetooth',disc(),part(l('M36 40L88 86L59 107V21L88 42L36 88',8),jade))
art('networkmanagement',disc(),part(l('M25 51Q64 16 103 51 M38 66Q64 42 90 66 M51 81Q64 69 77 81',8)),cap(c(64,95,6)))
art('volume',shell(p('M10 48Q10 43 15 43H35L62 22Q68 17 68 25V103Q68 110 62 106L35 85H15Q10 85 10 80Z'),clearBody),
 part(l('M35 46V82',5),light?'a7a7a8 7e7e80':'bababb 959596'),cap(l('M84 45Q102 64 84 83 M99 30Q131 64 99 98',8)))
art('lock_logout',disc(),etch(c(64,64,43),surface),part(c(64,64,39),body),cap(l('M47 46A27 27 0 1 0 81 46 M64 33V59',7)))
art('userswitcher',shell(c(86,45,20)+p('M61 91Q61 66 88 66Q119 66 119 95H61Z'),metal),
 shell(c(46,45,27)+p('M7 105Q9 73 46 73Q83 73 86 110H7Z')),cap(l('M95 105H117L109 98 M117 105L109 112',5)))
art('notifications',part(c(64,102,13),metal),shell(p('M55 22V18A9 9 0 0 1 73 18V22Q99 28 99 61Q99 81 111 91V100H17V91Q29 81 29 61Q29 28 55 22Z'),clearBody),cap(c(95,32,14)))
art('brightness',part(ticks(12,56,14,7),mark),shell(c(64,64,35)),cap(p('M64 37A27 27 0 0 1 64 91Z')))
art('weather',part(g(ticks(12,53,9,6),'translate(37 -3) scale(.74)'),gold),
 shell(c(84,44,28),gold),shell(p('M27 109A21 21 0 0 1 24 67A32 32 0 0 1 85 63A23 23 0 1 1 92 109Z'),clearBody))
art('org.kde.milou',shell(l('M81 81L111 111',21),clearBody),
 shell(c(53,53,45),clearBody),etch(c(53,53,34),light?metal:ink),part(c(53,53,29),light?ivory:glass),part(l('M34 50Q36 36 50 34',4),light?metal:ivory))
art('org.kde.kscreen',...windowFrame(),part(l('M25 51V36H41 M87 36H103V51 M25 77V92H41 M87 92H103V77',5),ivory),
 cap(l('M46 74L81 53 M65 50L83 52L80 70 M48 59L45 75L63 78',4)))
art('cameraindicator',shell(r(7,24,114,84,17)),part(c(64,67,34),metal),part(c(64,67,29),glass),
 etch(c(64,67,17),ink),cap(c(102,40,6)+c(57,60,6)))
art('keyboardindicator',tile(20),part(p('M26 65L64 27L102 65H81V82H47V65Z')+r(47,90,34,8,2)))
art('manage-inputmethod',box(),part(rep(18,i=>r(17+i%6*16,29+Math.floor(i/6)*19,13,14,3))),cap(r(31,87,66,11,4)))
art('org.saiko.paneltype',tile(),part(p('M18 92L40 31H52L74 92H62L58 78H34L29 92Z M37 68H55L46 43Z')),
 cap(p('M75 54Q80 49 91 49Q108 49 108 65V92H99V87Q94 94 85 93Q73 93 73 80Q73 66 98 66Q98 55 90 57Q83 57 78 61Z M98 73Q83 73 83 80Q83 86 89 85Q98 84 98 76Z')))
art('kimpanel',tile(),part(l('M25 97H99',5)),part(g(r(55,20,18,60,3)+p('M55 85H73L64 103Z'),'rotate(44 64 64)'),jade))
// Media and paper
const play=p('M50 37L89 64L50 91Z')
art('org.saiko.player',disc(),etch(c(64,64,45),surface),part(c(64,64,40),body),cap(play))
art('mediacontroller',shell(r(5,24,118,80,16)),cap(g(play,'translate(17 13) scale(.7)')),
 part(p('M18 45H23V70H18Z M24 58L39 46V70Z M89 46L104 58L89 70Z M105 45H110V70H105Z')),
 etch(r(20,83,88,5,2.5),surface),cap(r(20,83,35,5,2.5)+c(55,85,5)))
art('mediaframe',shell(r(7,16,114,96,7)),etch(r(16,25,96,78,3),surface),part(c(85,46,9),ivory),
 cap(p('M17 87L45 53L70 79L86 65L111 90V102H17Z')))
art('clipboard',shell(r(18,13,92,107,13)),part(r(26,26,76,86,5),paper),part(r(41,10,46,21,5)+c(64,13,10),metal),
 part(bars(39,48,[50,40,50,31],5,13),graphite))
art('notes',shell(p('M12 12H116V86L86 116H12Z'),light?paper:body),
 part(p('M86 116V86H116Z'),surface),part(bars(30,34,[66,56,39],6,15)))
art('comic',shell(p('M25 12H104Q120 12 120 31V77Q120 94 103 94H66L32 117L35 94H25Q8 94 8 77V31Q8 12 25 12Z'),clearBody),
 cap(c(37,54,7)+c(64,54,7)+c(91,54,7)))
art('org.kde.plasma_applet_dict',shell(r(17,9,94,110,10)),part(r(24,92,87,18,5),paper),cap(r(32,10,7,81,2)),
 part(p('M48 77L64 28H76L93 77H83L79 65H62L58 77Z M65 57H76L70 38Z')))
art('fifteenpuzzle',tile(15),etch(r(14,14,100,100,9),light?surface:glass),
 part(rep(15,i=>i===6?'':r(17+i%4*24,17+Math.floor(i/4)*24,22,22,4)),body),cap(r(65,41,22,22,4)))
art('colorpicker',shell(c(64,64,55)),part(c(64,40,19),gold),part(c(43,74,19),mark),part(c(85,74,19),enamel))
console.log(JSON.stringify(drawings))
