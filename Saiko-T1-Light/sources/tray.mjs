// Additional notification area glyphs and names, in the same 24-unit grid.
export function extendTray({panel,status,device,alias,color,owners,repeat,line,solid,rect,circle,dot,group,transform,spin,flip,thin,faint,slash,monitor,phone,keys,mouse,speed,web,lock,miniLock,drive,alert,disconnected,speaker,mic,webcam,phones,cloud,cloudTop,sun,moon,game,printer,settings,controls,pic,history,tick,star,music,refresh,sync,folder,person,bt,arcs,leaf,plane}){
const small=(shape,s=.75,x=0,y=0)=>transform(thin(shape,1.67/s),'translate('+x+' '+y+') scale('+s+')')
const warn=s=>group(s,'class="ColorScheme-NegativeText" stroke="currentColor"')
const badge=dot(19,5,2.4)
const checked=line('M13 18l3 3 6-7')
const tinyX=line('M16 15l5 5m0-5-5 5')
const block=rect(2.5,4,19,16,2.5)
const screen=rect(2,3.5,20,14,2.5)+line('M12 18v2.5M8 21h8')
const flash=solid('M13 3l-7 11h5l-1 7 8-11h-5Z')
// Plasma applets. Plain and symbolic names differ between a floating panel and the popup.
alias('preferences-system-performance','speedometer')
alias('network-connect','internet-web-browser-symbolic')
alias('input-num-on','draw-number')
alias('keyboard-layout','input-keyboard-virtual fcitx fcitx-keyboard fcitx-keyboard-us fcitx-keyboard-ru')
alias('input-caps-on','keyboard-caps-enabled keyboard-caps-locked')
status('keyboard-caps-disabled',faint(line('M4 13l8-8 8 8h-4v4H8v-4Z'))+slash)
status('input-combo-on',thin(line('M2 12l5-6 5 6H9v4H5v-4ZM4 19h6M16.5 6l-2 12M21 6l-2 12M14 10h8M13 14h8'),1.55))
for(const show of [true,false]){
 const keyset=rect(2,10,20,11,2)+repeat(4,i=>dot(6+4*i,14,1))+line('M8 17.5h8')
 status('input-keyboard-virtual-'+(show?'show':'hide'),keyset+line(show?'M8 7l4-4 4 4':'M8 3l4 4 4-4'))
}
status('input-touchscreen input-touchscreen-on',line('M8 18H5a2 2 0 0 1-2-2V5q0-2 2-2h14q2 0 2 2v7M10.5 16V9a1.6 1.6 0 1 1 3.2 0v4l5 1q2 .5 1.5 3L19 21h-7l-4-4q-1.6-2 1-2Z'))
status('input-dialpad',repeat(3,j=>repeat(3,i=>dot(6+6*i,5.5+5*j,1.6)))+dot(12,20.5,1.6))
status('input-mouse-click-left',mouse+line('M5 11h14M12 2v9')+solid('M6 10V8q0-4 5-5v7Z'))
status('input-mouse-click-right',mouse+line('M5 11h14M12 2v9')+solid('M18 10V8q0-4-5-5v7Z'))
status('input-mouse-click-middle',rect(5,2,14,20,7)+thin(line('M12 6v3'),3)+line('M5 12h14'))
status('input-mouse-click-left-double',small(mouse,.8,0,4)+thin(line('M14 4q3-3 5-1 2 2 0 4l-5 4h7')))
status('keyboard-enter',line('M21 5v8H4M10 7l-6 6 6 6'))
status('keyboard-spacebar',line('M3 10v5h18v-5'))
alias('input-touchpad-on','touchpad_enabled touchpad-indicator')
alias('input-touchpad-off','touchpad_disabled')
status('input-tablet tablet',rect(4,2,16,20,2.8)+dot(12,18.5))
status('computer-laptop laptop',rect(4,4,16,12,2)+line('M4 16l-2 3q0 1 2 1h16q2 0 2-1l-2-3'))
alias('video-display-symbolic','monitor tv video-television television video-display-external')
alias('input-gaming-symbolic','input-gamepad joystick gamepad')
status('input-tvremote',rect(7,2,10,20,3)+circle(12,9,2.1)+dot(10.5,15)+dot(13.5,15))
alias('audio-headphones-symbolic','headphones')
alias('audio-headset-symbolic','headset')
alias('audio-speakers-symbolic','speaker')
status('audio-radio radio',rect(2.5,7,19,14,2.5)+line('M5 7l13-5M6 12h5M6 16h3')+circle(16,14,2.9))
status('camera-ready',webcam+dot(9,12,1.9))
alias('camera-off','video-off video-card-inactive camera-web-disabled')
alias('microphone-sensitivity-muted','mic-off waveform-off microphone-muted audio-input-microphone-off')
alias('microphone-sensitivity-high','mic-on microphone-active mic-active')
alias('audio-input-microphone-symbolic','mic-ready microphone-ready')
status('audio-input-microphone-recording microphone-recording',small(mic,.87,0,2)+warn(dot(19,4.5,2.6)))
status('screen-share screen-sharing remote-desktop preferences-desktop-remote-desktop-symbolic desktop-sharing screen-share-monitor xdg-desktop-portal-kde-symbolic',screen+line('M8 13l8-6M11 7h5v5'))
status('screen-recording media-record-desktop screen-capture screencast screencast-active media-record-screen',screen+warn(dot(12,10.5,3.6)))
status('screen-recording-paused screencast-paused',screen+thin(line('M10 8v5M14 8v5'),2.25))
status('rotation-allowed',rect(7,4,10,16,2)+line('M3 13q-2-4 0-8l1 3M21 11q2 4 0 8l-1-3'))
status('rotation-locked-landscape',small(block,.74,0,2)+miniLock)
status('rotation-locked-portrait',small(phone,.82,-1,1)+miniLock)
const batteryBadge=rect(12.5,15,8,6,1.2)+line('M22 17v2M15 18h2')
for(const [n,shape] of [['input-mouse',mouse],['input-keyboard',keys],['phone',phone]])status(n+'-battery',small(shape,.69,0,0)+batteryBadge)
status('battery-ups ups',rect(4,2,16,20,3)+small(flash,.77,2.8,2.8))
const disk=circle(12,12,9.5)+circle(12,12,3)+line('M5 12a7 7 0 0 1 7-7')
status('drive-optical media-optical media-optical-audio media-optical-data media-optical-mixed-cd media-optical-video media-optical-recordable media-write-cd media-write-dvd media-optical-blu-ray',disk)
const card=line('M6 21q-2 0-2-2V8l5-6h9q2 0 2 2v15q0 2-2 2ZM10 6v3M13 6v3M16 6v3M8 16h8')
status('media-flash media-flash-memory-stick media-flash-sd-mmc media-flash-sd media-flash-mmc drive-removable-media-flash media-flash-sdhc',card)
alias('document-save','media-floppy')
alias('drive-harddisk-symbolic','drive drive-harddisk-root drive-harddisk-sata drive-harddisk-system drive-harddisk-ssd drive-harddisk-external drive-harddisk-nvme drive-removable-media-usb-harddisk')
status('drive-harddisk-encrypted drive-encrypted',small(drive,.68,0,2)+miniLock)
status('drive-multidisk drive-multipartition drive-partition drive-harddisk-partition',rect(3,3,18,7,2)+rect(3,14,18,7,2)+dot(17,6.5)+dot(17,17.5))
status('multimedia-player multimedia-player-ipod-mini-blue',rect(5,2,14,20,2)+line('M5 11h14')+circle(12,16.5,2.5))
alias('printer-symbolic','cups cupsprinter printer-status printer-network-symbolic printer-printing')
status('printer-error printer-warning',small(printer,.73,0,1)+warn(alert))
for(const [i,n] of ['low','','high','critical'].entries()){
 const angle=(-65+i*43)*Math.PI/180
 const dial=line('M4 18a9 9 0 1 1 16 0H4Z')
 const needle=line('M12 14L'+(12+6*Math.sin(angle)).toFixed(2)+' '+(14-6*Math.cos(angle)).toFixed(2))+dot(12,14,1.6)
 status('disk-quota'+(n?'-'+n:''),dial+(i===3?warn(needle):needle))
}
for(const [i,n] of ['cold','normal','warm'].entries()){
 const tube=line('M9 13V5a3 3 0 0 1 6 0v8a5 5 0 1 1-6 0Z')
 const fill=line('M12 17V'+(13-4*i))+dot(12,17,2.25)
 status('temperature-'+n,tube+(i===2?warn(fill):fill))
}
// Network strength and mobile radio. Preserve the access technology and the VPN lock.
alias('network-bluetooth','blueman blueman-tray blueman-active blueman-tray-active')
alias('network-bluetooth-inactive','blueman-disabled blueman-tray-disabled')
alias('network-wireless-0','nm-signal-00')
alias('network-wireless-20','nm-signal-25')
alias('network-wireless-40','nm-signal-50')
alias('network-wireless-80','nm-signal-75')
alias('network-wireless-100','nm-signal-100')
alias('network-wired-activated','network-rj45-female network-rj11-female')
status('network-modem network-mobile-available',rect(2,12,20,8,2)+line('M6 12V4M18 12V4')+dot(6,16)+dot(10,16))
status('network-wireless-hotspot network-hotspot network-wireless-tethering',dot(12,12,2)+line('M8 8a6 6 0 0 0 0 8M16 8a6 6 0 0 1 0 8M5 5a10 10 0 0 0 0 14M19 5a10 10 0 0 1 0 14'))
status('auth-sim sim-card',line('M5 4q0-2 2-2h6l6 6v12q0 2-2 2H7q-2 0-2-2Z')+rect(8.5,10,7,8,1))
status('auth-sim-locked',small(card,.71,0,1)+miniLock)
status('auth-sim-missing',small(card,.71,0,1)+tinyX)
const radio={
 '5g':'M6 0H1V4H4a2 2 0 0 1 0 5H1M15 1q-6-4-6 3.5t6 3.5V5h-2',
 'lte':'M0 0V9H4M4 0h6M7 0v9M16 0h-4v9h4M12 4h3',
 'edge':'M6 0H1v9h5M1 4h4',
 'gprs':'M7 1Q1-2 1 4.5T7 8V5H4',
 'umts':'M1 1Q6-2 6 2Q6 4.5 3 4.5Q6 4.5 6 7Q6 11 1 8M15 1q-6-4-6 3.5t6 3.5V5h-2',
 'hspa':'M1 0V9M7 0V9M1 4.5h6M10 4.5h6M13 1.5v6',
 'hsdpa':'M1 0V9M7 0V9M1 4.5h6M13 0V9M10 6l3 3 3-3',
 'hsupa':'M1 0V9M7 0V9M1 4.5h6M13 0V9M10 3l3-3 3 3'
}
for(let n=0;n<6;n++) for(const [type,tag] of Object.entries(radio))for(const locked of [false,true]){
 const bars=repeat(5,i=>{
    const v=thin(line('M'+(2.3+i*(locked?2.55:3.85))+' 21v-'+(1.2+i*1.8)),locked?1.58:2.25)
    return i<n?v:faint(v)
 })
 const typeLabel=transform(thin(line(tag),1.7),'translate(2.4 2) scale(1.01 .82)')
 const radioLock=thin(rect(15.7,16,6.6,5.6,1.1)+line('M17.3 16v-2a1.7 1.7 0 0 1 3.4 0v2'),1.55)
 status('network-mobile-'+n*20+'-'+type+(locked?'-locked':''),bars+typeLabel+(locked?radioLock:''))
}
const shield=line('M12 2l8 3v6q0 7-8 11-8-4-8-11V5Z')
status('firewall-applet firewall-applet-shields_up security-medium',shield+line('M5 10h14M12 10v10'))
status('firewall-applet-error firewall-applet-panic security-low',shield+warn(line('M12 7v5')+dot(12,15.5)))
alias('network-vpn','network-vpn-lock vpn-connected protonvpngui-connected wireguard wireguard-tray openvpn-connected')
alias('network-vpn-disconnected','vpn-disconnected protonvpngui-disconnected protonvpn-tray openvpn-disconnected')
alias('network-offline','protonvpngui-no-network')
alias('security-high','security-checked kpackagekit-security')
alias('system-software-update','kpackagekit-important discover-update-small install')
alias('update-none','kpackagekit-inactive')
alias('edit-delete','uninstall')
alias('view-sync','state-sync')
alias('dialog-error','state-error script-error apport')
alias('dialog-information','state-information showinfo')
alias('dialog-warning','state-warning')
alias('dialog-positive','state-ok')
alias('network-offline','state-offline')
alias('media-playback-pause','state-pause')
alias('edit-download','state-download')
alias('input-keyboard-battery','keyboard-battery-symbolic')
alias('user-away','user-idle user-away-extended')
alias('mail-unread','im-message-new konv_message')
alias('rating','non-starred')
status('starred',solid('M12 2.5l3 6.3 6.7 1-4.9 4.7 1.2 6.7-6-3.2-6 3.2 1.2-6.7-4.9-4.7 6.7-1Z'))
alias('date-time','appointment-reminder kalarm-active')
alias('view-calendar','meeting-organizer')
status('appointment-recurring',small(history,.73,0,1)+line('M14 18a4 4 0 1 0 3-5M20 11l-3 2 2 3'))
status('kalarm-disabled kalarm-partdisabled',history+slash)
status('image-missing',pic+slash)
const handset=line('M3 5q0-2 3-2h2l2 5-2.5 2q2 4.5 6.5 6.5l2-2.5 5 2v2q0 3-2 3Q4 19 3 5Z')
status('call-incoming',handset+line('M21 3l-7 7M14 5v5h5'))
status('call-outgoing',handset+line('M21 3l-7 7M16 3h5v5'))
status('call-missed',handset+warn(line('M15 4l6 6m0-6-6 6')))
// Day/night and precipitation are visible even when the weather panel hides its text.
// Terminate the sun and crescent on the cloud edge. Retain the three outer
// rays when a second row is needed for rain or snow.
const sunArc=line('M8.5 13a4.1 4.1 0 1 1 4.5-4')
const sunRays=line('M9 2v.6M2 9h.6M3.7 3.7l.6.6')
const smallSun=sunArc+sunRays+line('M13.7 4.3l.6-.6M3.7 14.3l.6-.6')
const smallMoon=line('M7.4 13.6A6 6 0 0 1 9.5 2.4Q7.3 7.5 13 9')
const rainSun=line('M8.8 11.4a3.3 3.3 0 1 1 3.3-3.3M8.8 2v.4M2.4 8.1h.6M3.6 3.3l.5.5')
const rainMoon=line('M7.5 12A5.2 5.2 0 0 1 9 2.4Q7.5 6.6 12 8.1')
const partCloud=line('M9.6 20a3.6 3.6 0 1 1 0-7.2 5 5 0 0 1 9.8.6A3.5 3.5 0 0 1 17.6 20Z')
const rainCloud=line('M9.5 16.3a2.6 2.6 0 0 1 .8-5.2 4.6 4.6 0 0 1 9 0A2.8 2.8 0 0 1 18 16.3Z')
const rainDrop=line('M11 19.5l-1 2M17 19.5l-1 2')
const snowDrop=dot(10,19.5)+dot(14,21)+dot(18,19.5)
const gust=line('M3 17h12q4 0 3-3M5 21h14')
status('weather-none-available weather-unknown',small(cloud,.72,0,2)+line('M16 14a3 3 0 1 1 4 2.6q-1 .5-1 1.5')+dot(19,21))
status('weather-few-clouds weather-few-clouds-day',smallSun+partCloud,sunArc+sunRays+partCloud)
status('weather-few-clouds-night weather-clouds-night',smallMoon+partCloud)
status('weather-clear-wind weather-few-clouds-wind',small(sun,.62,3,0)+gust)
status('weather-clear-wind-night weather-few-clouds-wind-night',small(moon,.63,3,0)+gust)
status('weather-clouds-wind weather-many-clouds-wind weather-overcast-wind weather-clouds-wind-night',small(cloud,.71,1,0)+gust)
status('weather-showers-night weather-showers-scattered-night',rainMoon+rainCloud+rainDrop)
status('weather-showers-scattered weather-showers-scattered-day',rainSun+rainCloud+rainDrop)
status('weather-hail',cloudTop+circle(7,18.5,1.3)+circle(16.5,18.5,1.3))
status('weather-snow-rain weather-freezing-rain weather-freezing-rain-day weather-freezing-rain-night weather-freezing-scattered-rain weather-freezing-scattered-rain-day weather-freezing-scattered-rain-night',cloudTop+line('M8 17l-2 4M14 17l-2 4')+dot(18,18)+dot(16.5,21))
for(const v of ['day','night']){
 status('weather-snow-'+v+' weather-snow-scattered-'+v,(v==='day'?rainSun:rainMoon)+rainCloud+snowDrop)
}
for(const v of ['freezing-scattered-rain','freezing','showers-scattered','snow-scattered','snow']){
 const mix='weather-'+v+'-storm'
 alias('weather-storm',mix+' '+mix+'-day '+mix+'-night')
}
// Canonical names are always symbolic here. The app launcher remains full colour.
const app=(key,extras,shape,smallShape)=>{
 const names=key+'-symbolic'+(extras?' '+extras:'')
 if(shape.startsWith('<')) panel(names,shape,smallShape)
 else alias(shape,names)
}
// Small notification marks. Use the launcher aliases only with the symbolic suffix
// so KIconLoader never picks a tray SVG in place of a colour application icon.
// Vary the length, tip and angle of the strokes as in the Claude sunburst.
// The taper leaves the centre open between rays, even on a compact panel.
const rays=(tips,width)=>repeat(tips.length,i=>{
 const [angle,len]=tips[i]
 const top=+(12-len).toFixed(2), edge=+(top+.55).toFixed(2)
 return spin(solid('M11.55 12.35L'+(12-width)+' '+edge+'Q'+(12-width)+' '+top+' 12 '+top+'T'+(12+width)+' '+edge+'L12.45 12.35Z'),angle)
})
const burst=[[4,8.65],[32,9.95],[59,8.4],[87,10.15],[116,9.2],[151,10.15],[183,8.3],[212,10.1],[240,8.8],[267,10],[297,9.05],[332,10.25]]
const compactAI={
 claude:rays(burst,.94),
 perplexity:thin(line('M12 2v20M5 8V2l7 6 7-6v6M5 16H2V8h20v8h-3M5 21V15l7-6 7 6v6l-7-5Z'),1.28),
 deepseek:thin(line('M2 9Q9 4 17 13Q19 11 17 4Q19 6 22 5L20 10Q19 15 16 17L18 19Q15 20 12 19Q3 21 2 9ZM9 15Q12 18 16 19'),1.65)+dot(13.45,12,1.05)
}
const ovalEye=x=>transform(dot(0,0,1.48),'translate('+x+' 11) scale(1 1.46)')
const aiMarks={
 helium:thin(repeat(3,i=>spin(line('M12 3v18'),60*i)),3.45),
 claude:rays(burst,1.04),
 opencode:rect(4.5,2.8,15,18.4,.4)+thin(rect(8.5,6.8,7,10.4,.15)+line('M9 10.4h6')),
 deepseek:thin(line('M2.25 9Q4 6.65 9 7L12 5.45 11.6 7.65Q14.6 9 17.45 12.5Q18.6 10.1 18.3 8.3Q16.25 6.7 17.25 3.9Q19.4 5.7 22.25 5.15Q21.95 7.8 20.25 8.7Q19.45 14.75 15.55 17.1L18.6 18.9Q14 20.4 9.3 15.2M2.25 9Q2.45 20.7 11 19.25'),1.64)+line('M12.15 11.4l.92.86'),
 'yandex-alice':line('M12 3C8 3 2.5 12 2.5 16C2.5 19.5 6.5 21 12 21S21.5 19.5 21.5 16C21.5 12 16 3 12 3Z'),
 codex:thin(line('M7 20C3 20 2 17 3 14Q0 10 4 7Q5 3 10 4Q13 1 17 5Q22 5 21 11Q24 15 19 18Q17 22 12 20Q9 23 7 20Z'))+line('M7.5 9.5L10 12L7.5 14.5M13 14h3.5'),
 gemini:line('M12 2C13.5 8 16 10.5 22 12C16 13.5 13.5 16 12 22C10.5 16 8 13.5 2 12C8 10.5 10.5 8 12 2Z'),
 perplexity:thin(line('M12 2v20M5 8V2l7 6 7-6v6M5 16H2V8h20v8h-3M5 21V14.6l7-6.1 7 6.1V21l-7-6Z'),1.33),
 grok:line('M14 4A8.3 8.3 0 0 0 4 15L2 21L9 14M10 20A8.3 8.3 0 0 0 20 9L22 3L12 13'),
 qwen:thin(repeat(3,i=>spin(line('M8.2 7.5L11 3h7l3 4.5h-9.5L10 10Z'),120*i)),1.64),
 mistral:thin(line('M2 20V4H6V8H9.8V12H14.2V8H18V4H22V20H17V14H7V20ZM2 20H8M16 20H22')),
 copilot:thin(line('M5 15H4Q1 15 3 10L5 5Q6 3 9 3H15Q19 3 18 8L15 18Q14 21 11 21H8Q5 21 6 17L9 7Q10 3 13 3M18 8H20Q23 8 21 14L19 19Q18 21 15 21H11')),
 notebooklm:line('M3 19V12a9 9 0 0 1 18 0v7M3 15a6.8 6.8 0 0 1 13.6 0v4M3 18a4.5 4.5 0 0 1 9 0v1'),
 kimi:thin(line('M5 5v15M5 14L15 4M9 10L20 20'),2.5)+dot(20,4,1.8),
 poe:thin(line('M6 4H15L18 7V12L15 15H9L5 18V15L3 13V7ZM10 19H17L21 15V9'))+dot(8,9.5)+dot(13,9.5),
 deepl:line('M12 2L21 7V17L15 20V22L3 16V7Z')+thin(line('M9 8L15 11.5L10 15'))+dot(9,8,1.4)+dot(15,11.5,1.4)+dot(10,15,1.4),
 cursor:line('M12 2L21 7V17L12 22L3 17V7ZM3 7H21L12 22V12Z'),
 windsurf:thin(line('M3 5L9 16Q12 21 12 16V8Q12 3 15 8L21 19V5'),2.45),
 antigravity:line('M2 21Q5 18 8 7Q12 -3 16 7Q19 18 22 21Q18 21 15 15Q12 10 9 15Q6 21 2 21Z'),
 githubcopilot:thin(line('M4 10Q3 3 12 3T20 10L22 13V17Q12 24 2 17V13ZM5 9Q9 13 12 6Q15 13 19 9M9 14v2M15 14v2'),1.8),
 claudecode:thin(line('M5 5H19V10H22V14H19V17H5V14H2V10H5ZM7 17v3M10 17v3M14 17v3M17 17v3M9 9v2M15 9v2')),
 geminicli:rect(3,3,18,18,3)+line('M9 8L16 12L9 16'),
 cline:rect(4,6,16,15,4)+line('M4 11L2 13L4 15M20 11L22 13L20 15M9 12v3M15 12v3M12 6V3')+dot(12,3,1.6),
 kiro:line('M5 12a8 8 0 0 1 16 0V15Q21 21 15 21L14 19Q10 22 8 20L8 18Q4 20 3 17ZM12 10V12M17 10V12'),
 openclaw:thin(line('M5 12C5 1 19 1 19 12Q19 18 12 20Q5 18 5 12ZM9 5L7 2M15 5L17 2M5 10Q0 8 3 14L5 15M19 10Q24 8 21 14L19 15M10 20v2M14 20v2'))+dot(9,10)+dot(15,10),
 ollama:thin(line('M4.5 21Q3 19 5 16Q3 14 5 11Q3 8 6 7C5 0 10 1 10 6H14C14 1 19 0 18 7Q21 8 19 11Q21 14 19 16Q21 19 19.5 21'))+circle(12,13,2.8)+dot(7.8,10,.88)+dot(16.2,10,.88),
 lmstudio:thin(line('M4 4H14M9 8H20M5 12H16M3 16H13M7 20H18'),2.4),
 openwebui:circle(9.3,12,7)+thin(line('M21 5v14'),2.8),
 cherrystudio:thin(line('M9 2L12 5L15 2M12 10C7 3 0 10 4 15Q6 18 9 15M15 15Q19 20 21 14C24 6 12 5 12 11C12 14 17 16 15 20Q12 24 9 20Q7 17 10 14')),
 huggingface:thin(line('M4 13C2 4 12 0 17 5Q21 8 20 13M2 14L6 19L10 21L11 18L6 14M22 14L18 19L14 21L13 18L18 14M10 12Q12 15 14 12'))+dot(9,9)+dot(15,9),
 openrouter:line('M12 18H9A6 6 0 0 1 9 6H18A3.5 3.5 0 1 1 18 13H16L21 18ZM9 6A6 6 0 1 1 9 18'),
 comfyui:line('M7 3H21L19 8H13L11 15H18L16 21H5L6 17H3Z'),
 midjourney:thin(line('M3 16L20 15L17 18H6ZM5 13Q9 9 5 2Q12 6 13 13ZM12 4Q18 8 19 13H16M2 21Q4 18 7 21Q10 18 12 21Q15 18 17 21Q20 18 22 21'),1.39),
 suno:line('M2 12H22C22 0 12 0 12 12S2 24 2 12Z'),
 sora:line('M5 17C.9 15.5 1.5 10 4 8.8Q5 4 10 4.5Q14 1 18 5.5Q23 6.8 21.3 12Q24 17 18 19Q14.5 23 10 20Q5.4 21 5 17Z')+spin(ovalEye(10)+ovalEye(15.7),-17),
 kling:thin(line('M3 10C6 0 21 0 18 9C16 16 9 20 8 14Q7 10 3 10ZM21 14C18 24 3 24 6 15C8 8 15 4 16 10Q17 14 21 14Z'))
}
for(const [key,mark] of Object.entries(aiMarks)){
 const aliases=color[key].aliases.map(n=>n+'-symbolic')
 app(key,[...aliases,key+'-tray',key+'-panel'].join(' '),mark,compactAI[key])
}
app('org.kde.dolphin','dolphin-symbolic dolphin-tray',line('M3 16V6q0-2 2-2h5l2 2h7q2 0 2 2v3M3 19C8 8 13 12 16 11l5-2q-1 4-6 7l-2 4H4Z')+dot(11,14.4,.85))
app('Alacritty','alacritty-symbolic alacritty-tray',line('M3 21l7-18h4l7 18M9 18l3-7 3 7'))
// The muzzle turns inwards and the tail curls around a single clear counter.
app('firefox','org.mozilla.firefox-symbolic firefox-tray firefox-panel',thin(line('M3.4 8.9Q2.85 6.45 4.15 4.2L7.2 6.55Q8.65 6.2 10.45 6.6L9.5 8.2 12.3 9.65 9.1 11.55Q7.4 12.65 8.95 14.4C13.05 18.95 20.3 13.55 15.9 7.9Q13 4.8 14.05 2Q21.9 6.25 21.65 12.5A9.72 9.72 0 1 1 3.4 8.9Z'),1.72))
app('spectacle','org.kde.spectacle-symbolic spectacle-tray spectacle-panel',line('M3 8V4h5M16 4h5v4M3 16v4h5M16 20h5v-4')+circle(12,12,4.7)+dot(18,8,.95))
app('gwenview','org.kde.gwenview-symbolic gwenview-tray',line('M2 12Q12 -3 22 12Q12 27 2 12Z M6 16l5-6 3.5 4 2-2 2.5 3')+dot(15,9))
app('elisa','org.kde.elisa-symbolic elisa-tray','media-playlist-normal')
app('plasmadiscover','org.kde.discover-symbolic discover-tray',line('M5 8h14l2 12H3ZM8 8V6a4 4 0 0 1 8 0v2M12 11l3 3-3 3')+dot(9,14))
app('fortnite','Fortnite-symbolic fortnite-tray',line('M7.5 3h10l-.6 4h-5v4h4l-.3 4H12v5l-4.5 1Z'))
app('spotify-launcher','spotify-symbolic com.spotify.Client-symbolic spotify-indicator spotify-tray spotify-panel',circle(12,12,9.8)+line('M6.5 9q6-2 11.5 1M7.5 12.5q5-1.6 9.5.7M8 16q4-1.5 8 .5'))
app('mpv','mpv-tray io.mpv.Mpv-symbolic','mediacontrol')
const film=thin(line('M3 4Q3 3 4 3H7Q8 3 8 4V9.5H16V4Q16 3 17 3H20Q21 3 21 4V20Q21 21 20 21H17Q16 21 16 20V14.5H8V20Q8 21 7 21H4Q3 21 3 20Z'),1.64)
app('haruna','org.kde.haruna-symbolic haruna-tray',film+repeat(3,i=>dot(5.5,6.7+5.3*i,.92)+dot(18.5,6.7+5.3*i,.92)),film+dot(5.5,12,1)+dot(18.5,12,1))
app('kwrite','kwrite-tray org.kde.kwrite-symbolic','edit-entry')
app('kate','kate-tray org.kde.kate-symbolic',line('M4 20l5-8 9-8 3-1-2 5-7 6-8 6ZM6 18l9-10M3 6h7M3 10h3M14 18h7M13 21h5'))
app('okular','okular-tray org.kde.okular-symbolic',circle(6.5,13,4)+circle(17.5,13,4)+line('M10.5 12q1.5-2 3 0M3 11l3-6h2M21 11l-3-6h-2'))
const calculator=rect(4,2,16,20,2.7)+line('M4 8h16')
app('accessories-calculator','kcalc-symbolic org.kde.kcalc-symbolic',calculator+thin(line('M7.4 12.5h3.4M9 10.8v3.4M13.9 12.5h2.7M7.8 17.6h2.5M14 16.4h2.75M14 19h2.75'),1.45),
 calculator+dot(9,12.5,1.24)+dot(9,17.5,1.24)+thin(line('M15 12.5v5'),2.3))
app('ark','org.kde.ark-symbolic ark-tray',rect(4,2.5,16,19,2.4)+thin(line('M12 3v9M9 5h3M12 8h3M9 11h3'))+rect(10.3,12.5,3.4,5,1.1))
app('utilities-system-monitor','ksysguard-symbolic org.kde.plasma-systemmonitor-symbolic plasma-systemmonitor-tray plasma-systemmonitor-symbolic',line('M2 16V6q0-2 2-2h16q2 0 2 2v10q0 2-2 2H4q-2 0-2-2ZM8 21h8M5 12h3l2.5-5 3.2 8 2.1-4H19'))
app('btop','btop-tray',line('M6 3h7a4.5 4.5 0 1 1 0 9H6ZM6 12h8a4.5 4.5 0 1 1 0 9H6Z'))
app('htop','htop-tray',thin(line('M4.5 3.75h3.25m-3.25 4h3.25m-3.25 4.25h3.25m-3.25 4h3.25m-3.25 4h3.25M16.25 3.75h3.25m-3.25 4h3.25m-3.25 4.25h3.25m-3.25 4h3.25m-3.25 4h3.25M8 12h8'),2.05))
app('org.pulseaudio.pavucontrol','pavucontrol-symbolic pavucontrol-tray kmix-symbolic kmix-tray','configure-toolbars')
app('hwinfo','kinfocenter-symbolic org.kde.kinfocenter-symbolic','dialog-information')
app('kwalletmanager','kwalletmanager5-symbolic org.kde.kwalletmanager-symbolic kwalletmanager-tray kwallet-tray kwallet-closed',line('M20 10V7H5a2 2 0 0 1 0-4h13v4M3 5v13q0 2 2 2h13q2 0 2-2v-2')+rect(13,10,9,6,2)+dot(16.5,13,1))
status('kwallet-open kwallet-unlocked',small(lock,.72,0,2)+checked)
app('preferences-desktop-emoticons','org.kde.plasma.emojier-symbolic',circle(12,12,9.4)+dot(8.5,10,1.1)+dot(15.5,10,1.1)+line('M8 14.5q4 5 8 0'))
app('kmenuedit','org.kde.kmenuedit-symbolic',line('M3 5h17M3 11h10M3 17h5M12 18l7-7 2 2-7 7-3 1Z'))
// All Cachy states share one C and three dots. Keep the state in its own corner.
const cachy=line('M15 4H7.5L2 12l5.5 8H16')+dot(20,5,1.4)+dot(16.6,10.4,1.85)+dot(20,15.8,2.35)
app('cachyos','distributor-logo-cachyos-symbolic cachyos-tray',cachy)
const update=transform(thin(cachy,2.13),'translate(.4 -.4) scale(.8)')
panel('cachy-update_updates-available-blue cachy-update_updates-available cachy-update_updates-available-white cachy-update_updates-available-dark cachy-update_updates-available-blue-cb cachy-update_updates-available-light cachy-update_updates-available-light-cb cachy-update_updates-available-dark-cb',update+line('M19.2 15.8V22M16.1 19l3.1 3 3.1-3'))
panel('cachy-update_blue cachy-update_none-blue cachy-update_no-updates-blue cachy-update-blue-symbolic',update+line('M15.2 19.3l2.4 2.2 4.5-5'))
app('org.cachyos.KernelManager','cachyos-kernel-manager-symbolic','preferences-devices-cpu')
app('org.cachyos.scx-manager','scx-manager-tray','configure')
app('cachyos-pi','octopi-tray',line('M3 7l9-5 9 5v10l-9 5-9-5ZM3 7l9 5 9-5M12 12v10M8 4.5l9 5'))
app('nvidia-settings','nvidia-symbolic nvidia-tray prime-nvidia optimus-indicator-nvidia optimus-tray-nvidia',line('M21.85 14.25C16.5 20.95 7.4 19.95 2.15 12Q10.55 .35 21.8 9.9L17.6 13.2C14.3 8.65 9.9 8.35 7.4 12.1Q10.2 16.15 14.55 14.55L12.1 12.05'))
app('filelight','org.kde.filelight-symbolic',circle(12,12,9.5)+circle(12,12,5.5)+line('M12 2.5V12l7 6M3 10l4 1'))
app('partitionmanager','org.kde.partitionmanager-symbolic',circle(12,10,7.3)+line('M12 3v7h7.3M12 10l-5 5M3 21h18M10 19v3'))
app('btrfs-assistant','btrfs-tray',circle(12,12,9.4)+line('M6 12h5l4-5M11 12l4 5')+dot(15.6,7,1.6)+dot(15.6,17,1.6))
app('LimineSnapperSync','limine-snapper-sync limine-snapper-notify limine-restore-notify','view-sync')
app('com.heroicgameslauncher.hgl','heroic-symbolic heroic-tray heroic-games-launcher-symbolic',line('M3.5 7 12 2l8.5 5-1.7 9L12 22l-6.8-6ZM12 6l-1.5 6L12 16l1.5-4Z M9.5 16h5M12 16v2'))
app('net.lutris.Lutris','lutris-symbolic lutris-panel lutris-tray',line('M21 8q-5-7-11-3C2 4 0 15 7 20q6 4 12-2c-7 3-11-3-8-7 2-3 7 2 10-1ZM12 6q0-4 4-3')+dot(17,7,.95))
app('wine','wine-tray winecfg-symbolic',line('M6 3h12l1 5a7 7 0 0 1-14 0ZM5 8q4-2 7 0t7 0M12 15v6M7 21h10'))
app('io.github.Faugus.faugus-launcher','faugus-launcher-symbolic faugus-tray faugus-mono',thin(line('M4 12V6q0-4 4-2l4 3 4-3q4-2 4 2v6M7 8l2 2M17 8l-2 2M4 13q1-2 4-2h8q3 0 4 2l2 5q0 5-4 2l-2-2H8l-2 2q-4 3-4-2ZM6 15h3M7.5 13.5v3'))+dot(15,15.5,.9)+dot(17.8,14,.9))
app('io.github.benjamimgois.goverlay','goverlay-symbolic goverlay-tray',rect(2,3,14,13,2)+line('M19 7v11H6M22 10v11H9'))
app('org.gnome.Meld','meld-symbolic',line('M3 20V4m18 0v16M3 8h5q2 0 4 4t4 4h5M21 8h-4q-2 0-3 2M3 16h4q2 0 3-2'))
app('micro','micro-tray',line('M8 5L4 21M7 11q-1 7 5 4l5-5 1-5-3 10q0 3 5-1'))
app('gvim','vim-symbolic',line('M2 12l10-10 10 10-10 10ZM8 8l3 9 5-9'))
const chrome=circle(12,12,9.6)+circle(12,12,4)+repeat(3,i=>spin(line('M12 8h8.5'),120*i))
app('google-chrome','google-chrome-tray google-chrome-panel chromium-tray chromium-symbolic google-chrome-no-notification-disabled',chrome)
status('google-chrome-notification',small(chrome,.84,0,3)+badge)
status('google-chrome-notification-disabled',chrome+slash)
app('brave-desktop','brave-tray brave-browser-symbolic brave-browser-panel',thin(line('M12 2l5 1 2-.3 2 3-1 3 1 2-4 8-5 3-5-3-4-8 1-2-1-3 2-3 2 .3ZM6.5 8l4 1-1 4 2.5 1.6 2.5-1.6-1-4 4-1M10 17l2-1 2 1'),1.6))
app('microsoft-edge','microsoft-edge-tray',line('M3 14C0 3 17-3 21 9q2 7-7 6c6-11-13-7-7 4M3 12a9.5 9.5 0 0 0 17 5c-10 4-14-6-9-9'))
app('vkcube','vkcubepp-symbolic','cachyos-pi-symbolic')
app('code','code-tray code-oss-symbolic com.visualstudio.code-symbolic',thin(line('M16.45 2.5L21.2 4.35V19.65L16.45 21.5 9.5 15.25 5 18.65 2.4 16.8 7.05 12 2.4 7.2 5 5.35 9.5 8.75ZM16.45 2.5V21.5M16.45 8.65L12 12 16.45 15.35'),1.59))
app('vscodium','vscodium-tray codium-symbolic com.vscodium.codium-symbolic vscodium-bin-symbolic vscodium-insiders-symbolic com.vscodium.codium-insiders-symbolic',
 thin(line('M11.8 21.2Q11.55 15.55 16 14Q20.8 12.65 18.85 6.15M16.1 13.9Q20.9 13.8 22 12.9M11.65 19.25Q10.95 17.25 7.15 16Q2.9 14.8 2.4 8.1M6.9 15.9Q5.95 11.35 8.7 9.8M12.7 16Q15 10.55 13.35 6.55Q12.65 4.65 13.4 2.75M13.65 7.1Q11.9 5.55 9.45 5.55'),2.25))
const qt=line('M3 6l3-3h15v14l-4 4H3Z')
for(const [n,g] of Object.entries({assistant:'M8 16l4-9 4 9M9.5 13h5',designer:'M9 7h2a5 5 0 1 1 0 10H9Z',linguist:'M9 7v10h6',qdbusviewer:'M6 8h1a4 4 0 0 1 0 8H6ZM13 8l2 8 3-8'}))app(n,'',qt+thin(line(g),1.6))
app('qv4l2','qv4l2-tray',block+circle(12,12,5)+dot(12,12,1.5))
app('qvidcap','qvidcap-tray',block+warn(dot(12,12,4)))
app('winetricks','protontricks-symbolic',line('M3 7h9v3a4.5 4.5 0 0 1-9 0ZM7.5 15v5M4 20h7M13 17l7-10M15 3h3M22 3v2'))
alias('utilities-terminal-symbolic','org.kde.konsole-symbolic konsole-symbolic konsole-tray')
// The left arm is part of the rim. Keep one clear aperture at each joint.
// Open the lower right of the rim for status marks instead of crossing the linkage.
const steamArm='L7.41 17.3A1.97 1.97 0 1 0 8.94 13.67L2.08 10.77'
const steamLink='M7.16 12.92L11.16 8.56A3.91 3.91 0 1 1 15.1 12.59L10.05 16.23'
const steamMark=rim=>thin(line(rim+steamArm+steamLink))+dot(15.07,8.68,1.52)
panel('steam_tray_mono steam-tray steam-panel steam-symbolic',steamMark('M2.08 10.77A10 10 0 1 1 2.54 15.24'))
const steamStatus=steamMark('M2.08 10.77A10 10 0 1 1 21.93 13.18M13.45 21.89A10 10 0 0 1 2.54 15.24')
alias('steam-symbolic','com.valvesoftware.Steam-symbolic steam_tray steam-tray-icon')
alias('cachy-update-blue-symbolic','cachy-update-dark cachy-update-light arch-update-tray arch-update-symbolic')
alias('kdeconnect-tray','kdeconnectindicator kdeconnect-indicator-symbolic')
alias('telegram-panel','snap.telegram.desktop.-symbolic')
alias('telegram-attention-panel','snap.telegram.desktop.-attention-symbolic')
alias('telegram-mute-panel','snap.telegram.desktop.-mute-symbolic')
// Alternate states and other StatusNotifier names distributed with Plasma.
// Never substitute a gamepad or headphones for a speaking or deafened user.
const discord=thin(line('M7.85 17.15L6.65 19.15Q4.1 18.5 2 16.65Q1.9 10.4 5.3 5.95L9 4.85 9.75 6.4Q12 6 14.25 6.4L15 4.85 18.7 5.95Q22.1 10.4 22 16.65Q19.9 18.5 17.35 19.15L16.15 17.15M6.5 16Q12 18.55 17.5 16'),1.64)
 +transform(dot(8.35,0,1.48)+dot(15.65,0,1.48),'translate(0 11.9) scale(1 1.22)')
const talking=transform(discord,'translate(-.1 -.9) scale(.82)')
panel('discord-tray discord-tray-connected discord-symbolic com.discordapp.Discord-symbolic',discord)
panel('discord-tray-unread',transform(discord,'translate(.15 3) scale(.87)')+dot(20,4.2,2.4))
panel('discord-tray-speaking',talking+line('M14.75 18.75v2.05M18.25 17v4M21.75 14v5.75'))
panel('discord-tray-deafened',talking+line('M16.65 17.65l4.25 4.15m0-4.15-4.25 4.15'))
panel('discord-tray-muted',talking+line('M15 20h6.5'))
// Vesktop's VC monogram, with the offset corners of its two pixel letters.
app('vesktop','vesktop-tray dev.vencord.Vesktop-symbolic',thin(line('M2.65 3.75V11L6.5 15 10.35 11V3.75M21.3 12V10h-1.6V8.45h-4.5V10h-1.6v8.65h1.6v1.58h4.5v-1.58h1.6v-2'),1.85))
panel('steam-tray-offline steam_tray_offline',steamStatus+line('M16.8 16.8l4.7 4.7m0-4.7-4.7 4.7'))
panel('steam-tray-attention steam_tray_urgent',steamStatus+dot(19,19,2.7))
// The corner remains free for one check, cross, or small rotating sync arc.
const done=line('M15.25 19.1L17.6 21.3 22 16.6'),failed=line('M16.8 16.75l4.55 4.55m0-4.55-4.55 4.55')
const pending=thin(line('M21.3 17.4a3.1 3.1 0 1 0 .45 3.35M21.72 15.25v2.6H19.2'),1.47)
const boxes=thin(line('M2 6l5-3 5 3-5 3ZM12 6l5-3 5 3-5 3ZM2 12l5-3 5 3-5 3ZM12 12l5-3 5 3-5 3ZM7 18l5-3 5 3-5 3Z'),1.4)
const miniBoxes=thin(line('M2 5.5L6 3l4 2.5L6 8ZM10 5.5L14 3l4 2.5L14 8ZM2 10.5L6 8l4 2.5L6 13ZM10 10.5L14 8l4 2.5L14 13ZM6 15.5l4-2.5 4 2.5-4 2.5Z'),1.36)
const rings=y=>circle(4.4,y,2.63)+circle(12,y,4.88)+circle(19.6,y,2.63)
panel('dropboxstatus-logo dropboxstatus-blank dropbox-panel dropbox-tray',boxes)
panel('dropboxstatus-idle',miniBoxes+done)
panel('dropboxstatus-x',miniBoxes+failed)
panel('dropboxstatus-busy',miniBoxes+pending)
panel('dropboxstatus-busy2',miniBoxes+transform(pending,'rotate(180 18.95 18.95)'))
panel('nextcloud-client nextcloud-tray nextcloud-client-desktop-symbolic',rings(12))
panel('nextcloud-idle nextcloud-ok',rings(9.25)+done)
panel('nextcloud-error',rings(9.25)+failed)
panel('nextcloud-sync nextcloud-syncing',rings(8.7)+pending)
panel('nextcloud-pause nextcloud-paused',rings(9.25)+line('M17 16.5v4.8M21 16.5v4.8'))
panel('cloud-sync-ok',small(cloud,.79,0,0)+checked)
panel('cloud-sync-error',small(cloud,.74,0,0)+tinyX)
panel('transmission-tray-icon transmission-panel transmission-tray',line('M9 3h6v7h4l-7 7-7-7h4ZM4 15l-2 5h20l-2-5'))
panel('flameshot-tray flameshot-symbolic',line('M12 2q-1 6 4 8l2-4c8 11-2 17-8 15C2 19 1 11 7 7q-1 4 2 4Q8 5 12 2Z'))
panel('zeal-tray',rect(3,3,18,18,4)+line('M8 8h8l-8 8h8'))
const obs=circle(12,12,9.55)+thin(repeat(3,i=>spin(line('M12 12C16.2 12.35 18.8 9.05 17.65 5.88C17.18 4.55 15.94 3.35 14.2 2.72'),i*120)),1.54)
panel('obs-tray obs-studio-symbolic',obs)
panel('obs-tray-active obs-tray-recording',transform(obs,'translate(.4 .4) scale(.81)')+warn(dot(19.2,19.1,3.05)))
panel('keepassxc-monochrome-dark keepassxc-monochrome-light org.keepassxc.KeePassXC-monochrome-dark org.keepassxc.KeePassXC-monochrome-light',circle(8,8,5.5)+line('M12 12l9 9M15 15l3-3M18 18l3-3')+dot(7,7))
alias('document-encrypt','keepassxc-monochrome-dark-locked keepassxc-monochrome-light-locked org.keepassxc.KeePassXC-monochrome-dark-locked org.keepassxc.KeePassXC-monochrome-light-locked')
alias('network-vpn','haguichi-connected com.github.ztefn.haguichi-connected')
alias('network-vpn-disconnected','haguichi-disconnected com.github.ztefn.haguichi-disconnected')
for(let i=1;i<=3;i++)status('haguichi-connecting-'+i+' com.github.ztefn.haguichi-connecting-'+i,small(lock,.69,4,-1)+repeat(3,j=>j<i?dot(7+j*5,20,1.35):faint(dot(7+j*5,20,1.35))))
alias('user-available','irc-channel-joined')
alias('user-offline','irc-channel-parted')
alias('appointment-recurring','task-recurring')
alias('appointment-reminder','task-reminder')
alias('dialog-positive','task-complete')
for(let i=0;i<5;i++)status('task-process-'+i,circle(12,12,9.4)+repeat(4,j=>{
 const sector=spin(solid('M13 11V5Q18 6 19 11Z'),90*j)
 return j<i?sector:faint(sector)
}))
alias('view-refresh','process-working-symbolic')
for(const [n,target] of [['audio-on','audio-volume-high-rtl'],['audio-off','audio-volume-muted-rtl'],['audio-ready','audio-volume-medium-rtl'],['mic-ready','audio-input-microphone-symbolic'],['mic-on','microphone-sensitivity-high-rtl']])alias(target,n+'-rtl '+n+'-symbolic-rtl')
device('uav uav-quadcopter',repeat(4,i=>spin(circle(6,6,3.3)+line('M8.5 8.5L12 12'),i*90)))
alias('preferences-desktop-emoticons-symbolic','ime-emoji fcitx-emoji')
alias('input-keyboard-virtual-show','fcitx-vk-active')
alias('input-keyboard-virtual-hide','fcitx-vk-inactive')
alias('edit-rename','ime-handwriting-on fcitx-handwriting-active')
status('ime-handwriting-off fcitx-handwriting-inactive',line('M4 15L16 3l5 5L9 20l-6 1Z')+slash)
alias('notifications','ime-remind-on fcitx-remind-active')
alias('notifications-disabled','ime-remind-off fcitx-remind-inactive')
status('ime-fullwidth fcitx-fullwidth-active',rect(3,4,18,16,2)+line('M6 12h12M9 9l-3 3 3 3M15 9l3 3-3 3'))
status('ime-halfwidth fcitx-fullwidth-inactive',rect(3,4,18,16,2)+line('M12 4v16')+solid('M5 6h5v12H5Z'))
status('ime-punctuation-fullwidth fcitx-punc-active',circle(7,14,2.4)+circle(16,14,2.4)+line('M18.4 14q0 4-4 5'))
status('ime-punctuation-halfwidth fcitx-punc-inactive',dot(7,15,1.8)+dot(15,15,1.8)+line('M16 15q0 3-2 4'))
// Short monoline labels distinguish input methods without depending on installed fonts.
const abcs={A:'M0 9L2.5 0 5 9M1 6h3',B:'M0 0h3a2.2 2.2 0 0 1 0 4.5H0h3a2.2 2.2 0 0 1 0 4.5H0Z',C:'M5 1Q0-2 0 4.5T5 8',E:'M5 0H0V9H5M0 4.5h4',G:'M5 1Q0-2 0 4.5T5 8V5H3',H:'M0 0v9M5 0v9M0 4.5h5',J:'M5 0v6q0 5-5 2',K:'M0 0v9M5 0L0 5l5 4',P:'M0 9V0h2.5a2.5 2.5 0 0 1 0 5H0',Q:'M0 3q0-3 2.5-3T5 3v3q0 3-2.5 3T0 6ZM3 6l3 4',R:'M0 9V0h2.5a2.5 2.5 0 0 1 0 5H0l5 4',S:'M5 1C0-2-2 4 2.5 4.5S5 11 0 8',T:'M0 0h5M2.5 0v9',U:'M0 0v6q0 3 2.5 3T5 6V0',W:'M0 0l1 9 1.5-5L4 9 5 0',Y:'M0 0l2.5 5L5 0M2.5 5v4',Z:'M0 0h5L0 9h5'}
const methods={anthy:'A',bopomofo:'B',cangjie:'CJ',chewing:'CH',erbi:'E',googlepinyin:'GP',hangul:'H',libkkc:'K',libskk:'SK',pinyin:'PY',quanpin:'QP',rime:'R',shuangpin:'SP',sunpinyin:'S',unikey:'U',wubi:'W',ziranma:'Z'}
for(const [m,abbr] of Object.entries(methods)){
 let ids='ime-'+m+' fcitx-'+m
 if(['bopomofo','chewing','pinyin','quanpin','shuangpin'].includes(m))ids+=' ime-libpinyin-'+m+' fcitx-'+m+'-libpinyin'
 status(ids,block+repeat(abbr.length,i=>transform(thin(line(abcs[abbr[i]]),1.4),'translate('+(abbr.length===1?9.5:5.5+i*8)+' 7.5)')))
}
status('ime-wubipinyin fcitx-wbpy',block+transform(thin(line(abcs.W),1.3),'translate(5.5 7.5)')+transform(thin(line(abcs.P),1.3),'translate(13.5 7.5)'))
status('ime-chinese-simplified fcitx-chttrans-inactive',rect(4,7,16,9,1)+line('M12 2v20'))
status('ime-chinese-traditional fcitx-chttrans-active',thin(line('M4 5h16M8 3v5M16 3v5M4 10h16M3 14h18M5 18h14M7 11v6M17 11v6M12 8v14'),1.45))
// Some launchers from the extended collection also publish symbolic SNI names.
// Keep their application artwork separate from notification and activity states.
alias('obs-tray','obs-symbolic com.obsproject.Studio-symbolic')
alias('transmission-tray-icon','transmission-symbolic transmission-gtk-symbolic transmission-qt-symbolic')
alias('nextcloud-client','nextcloud-symbolic com.nextcloud.desktopclient.nextcloud-symbolic')
alias('dropboxstatus-logo','dropbox-symbolic com.dropbox.Client-symbolic')
alias('keepassxc-monochrome-dark','keepassxc-symbolic org.keepassxc.KeePassXC-symbolic')
alias('flameshot-tray','org.flameshot.Flameshot-symbolic')
const chatBubble=line('M4 16a9 9 0 1 1 4 4l-5 1Z')
// Give the inherited status names explicit drawings. Some panel themes use
// empty "grey" placeholders or draw the whole outline in the highlight colour.
const missed=line('M8.6 4.5A6.5 6.5 0 0 1 14 3.8M18.5 10q0 2 1 4M5.9 7.7q-.4 1-.4 2.3c0 3-1 4.2-2 5.7-.6.9.1 2 1.2 2h12.5M10 20.5q2 2.2 4 0')
status('notification-disabled-new',missed+slash+dot(19,5,2.4))
status('pamac-tray-update',line('M12 2l8.5 3.5v5Q20.5 18 12 22 3.5 18 3.5 10.5v-5ZM12 16V7m-3.5 3.5L12 7l3.5 3.5'))
panel('clementine-panel-grey',line('M3 10a9 9 0 0 0 18 0ZM12 10v9M5.7 16.3 12 10l6.3 6.3M10 6q2-4.5 8-3.5Q16 7 10 6Z'))
panel('strawberry-panel-grey',line('M12 21Q8 21 4 12 1 5 12 6q11-1 8 6-4 9-8 9ZM7 3l5 3 5-3M12 6V2')+dot(9,11,1)+dot(15,11,1)+dot(12,15,1))
alias('system-reboot','system-shutdown-panel-restart')
status('alarm-clock-triggered',circle(12,13,8)+line('M3 6l4-4M17 2l4 4M5 21l1-2M19 21l-1-2')+warn(line('M12 9v4')+dot(12,16.5)))
status('laptop-disconnected',rect(4,4,16,12,2)+line('M4 16l-2 3q0 1 2 1h16q2 0 2-1l-2-3')+slash)
status('tablet-disconnected',rect(4,2,16,20,2.8)+dot(12,18.5)+slash)
status('octopi-error',line('M13 21l-1 .6-9-5V7l9-5 9 5v4M3 7l9 5 9-5M12 12v9M8 4.5l9 5')+warn(tinyX))
status('simplescreenrecorder-error',line('M13 18H4q-2 0-2-2V6q0-2 2-2h16q2 0 2 2v5M9 18v3H6')+dot(11,10.5,2.7)+warn(tinyX))
status('uget-tray-error',line('M9 3v12M4 10l5 5 5-5M3 16v4h10')+warn(alert))
status('teamviewer-indicator-error',line('M12 21a9.5 9.5 0 1 1 9.5-10M6 10h12M8.5 7.5 6 10l2.5 2.5M15.5 7.5 18 10l-2.5 2.5')+warn(line('M16 16l5 5m0-5-5 5')))
status('whatsapp-warning',chatBubble+warn(line('M12 7v5')+dot(12,16)))
status('whatsapp-warning-msg',line('M14 3a9 9 0 0 0-10 13l-1 5 5-1a9 9 0 0 0 13-10')+dot(19,5,2.4)+warn(line('M12 7v5')+dot(12,16)))
app('whatsapp','whatsapp-tray whatsapp-panel whatsapp-desktop-symbolic',chatBubble+thin(line('M8 8q-1 6 7 9l2-2-3-2-1 1-3-3 1-1-2-3Z'),1.3))
app('signal-desktop','signal-symbolic signal-tray org.signal.Signal-symbolic',thin(group(chatBubble,'stroke-dasharray="2 2"')+line('M6.5 15a6.1 6.1 0 1 1 3 2.5l-3.5.6Z'),1.35))
app('slack','slack-tray slack-panel com.slack.Slack-symbolic',thin(repeat(4,i=>spin(rect(3,8,7.6,3,1.5)+dot(9,4.6,1.6),90*i)),1.4))
app('element-desktop','element-symbolic element-tray element-desktop-tray im.riot.Riot-symbolic',thin(repeat(4,i=>spin(line('M10.45 2.8A7.15 7.15 0 0 1 17.6 9.95'),i*90)),2.35))
app('zoom','zoom-tray Zoom-symbolic us.zoom.Zoom-symbolic',rect(2,6,13,12,3)+line('M15 10l6-4v12l-6-4'))
app('teams','teams-tray teams-for-linux-symbolic',rect(2.5,7,12,13,2)+line('M6 11h5M8.5 11v5M10 5a3 3 0 1 1 6 1M17 11h4v4q0 4-4 4')+dot(20,7,1.65))
app('thunderbird','thunderbird-tray thunderbird-panel org.mozilla.Thunderbird-symbolic',thin(line('M3 16Q0 6 10 4l-1-2c10 0 14 8 11 15-2 5-11 7-14 1M3 10h13v8H6ZM4 10l6 5 6-5'),1.6))
app('qbittorrent','qbittorrent-tray qbittorrent-panel org.qbittorrent.qBittorrent-symbolic',thin(circle(12,12,10)+circle(8,12,2.7)+circle(16,12,2.7)+line('M10.7 9.5V18M13.3 6v8.5'),1.4))
app('bitwarden','bitwarden-tray com.bitwarden.desktop-symbolic',line('M4 4l8-2 8 2v7q0 6-8 11-8-5-8-11ZM12 3v18'))
app('1password','1password-tray',circle(12,12,9.5)+line('M10 6h4v4l-1 1 1 1v6h-4v-3l1-1-1-1Z'))
const syncNodes=line('M2.6 13L12 12 19.2 5.8M12 12l5 8')+dot(2.6,13,1.85)+dot(19.2,5.8,1.85)+dot(17,20,1.85)+dot(12,12,2.1)
const syncthing=thin(circle(12,12,9.35),1.5)+syncNodes
app('syncthing','syncthing-tray syncthingtray-symbolic syncthing-gtk-symbolic syncthing-idle si-syncthing-idle si-syncthing-0',syncthing)
const syncStatus=transform(syncthing,'scale(.728)')
panel('syncthing-sync syncthing-syncing',syncStatus+pending)
panel('syncthing-error',syncStatus+failed)
panel('si-syncthing-unknown',syncStatus+line('M16.4 15.75q.5-2.6 3.2-2 2.9.9.6 3.1l-1.6 1.4')+dot(18.6,21.3))
for(let frame=1;frame<12;frame++)panel('si-syncthing-'+frame,spin(syncthing,30*frame))
app('protonvpn','proton-vpn-logo-symbolic protonvpn-logo-symbolic',line('M3 7l4-4h13q2 0 1 2l-8 15q-1 2-2 0ZM3 7h15L9 16'))
app('localsend','localsend-tray org.localsend.localsend_app-symbolic',circle(12,12,3)+repeat(4,i=>spin(line('M7 5q5-4 10 0'),90*i)))
app('docker-desktop','docker-tray docker-symbolic',thin(line('M2 12h15q0-5 3-5l1 4 2 .5-4 2c-2 8-15 9-17-1.5ZM5 11V8h10v3M9 10V5h3v6'),1.5))
// These seven KDE apps previously inherited filled masks. Preserve the
// distinctive launcher silhouettes with the same pen as the other tray IDs.
app('ktorrent','ktorrent-tray org.kde.ktorrent-symbolic',
 thin(line('M8.2 11.4V3.2h7.6v8.2M3.8 12.6L12 21l8.2-8.4M3.8 12.6q2.2 2.4 4.45.15Q10 10.7 12 12.75q2.35 2.1 4.2.1 1.8-2 4-.25'),1.65)+dot(2.8,9.2,1.08)+dot(5.1,6.6,.93)+dot(18.95,6.5,.95)+dot(21.3,9.35,1.08))
app('kget','kget-tray org.kde.kget-symbolic',line('M9.3 3h5.4v7h4.25L12 17 5.05 10H9.3ZM4 20.8h16'))
app('yakuake','yakuake-tray org.kde.yakuake-symbolic',line('M2 3.25h20M3.9 3.5v15q0 2 2 2h12.2q2 0 2-2v-15M7.8 8.6l3.35 3.3-3.35 3.3M13 15.2h3.65'))
app('amarok','amarok-tray org.kde.amarok-symbolic',
 thin(line('M2.75 16.4L6.5 13.95 3.55 8.3 8.7 8.85Q10.4 7 14.5 6.85L21.6 4.25 19.35 9.1 21.3 10.85Q12.45 12.95 14 21.4M11.35 10.6l1.9-1.05'),1.85))
app('alligator','alligator-tray org.kde.alligator-symbolic',
 thin(line('M3.5 20.85L8 14.5 10.8 3.1 12.55 3.3 9.4 16.25 21.6 14.4 21.7 16 4.2 21.4ZM12.3 5.2Q17.15 6.25 20.4 9.65L11.75 7.7M13.55 11.3Q16.15 12.6 17 15'),1.53)+circle(4.4,11.65,2.26))
const remote=rect(2,3.5,20,14.4,2.15)+line('M12 18v2.8M8 21h8')
const shareNodes=thin(line('M15.4 7.45L8.75 10.6l6.65 3.25'),1.31)
app('krfb','org.kde.krfb-symbolic krfb-tray',remote+shareNodes+dot(8.45,10.6,1.72)+dot(15.5,7.45,1.6)+dot(15.5,13.85,1.6),
 thin(remote,1.58)+shareNodes+dot(8.45,10.6,1.48)+dot(15.5,7.45,1.43)+dot(15.5,13.85,1.43))
const vaultFolder=line('M9.25 19.4H4a2 2 0 0 1-2-2V5.8q0-2 2-2h5l2.4 2.4h8.45q2 0 2 2v3.55')
const vaultLock=line('M14.2 14.45v-1.9a2.8 2.8 0 0 1 5.6 0v1.9')+rect(12.4,14.5,9.2,6.6,1.6)
app('plasmavault','org.kde.plasmavault-symbolic plasmavault-tray',vaultFolder+vaultLock)
status('plasmavault_error',vaultFolder+warn(vaultLock+line('M7.25 8.55v3.25')+dot(7.25,15)))
app('vlc','vlc-tray vlc-panel org.videolan.VLC-symbolic',line('M6 17l5-14h2l5 14M8 12h8M10 8h4M4 17h16l2 4H2Z'))
app('obsidian','obsidian-tray md.obsidian.Obsidian-symbolic',line('M4 15l2-7 9-6 2 6 3 7-3 7-9-2ZM15 3l-5 8 7 10M5 15l5-4'))
}
