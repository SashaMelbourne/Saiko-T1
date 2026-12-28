// Controls shared by Plasma, Kirigami and the KDE desktop applications.
import {readFileSync} from 'node:fs'
export function extendKde({icon,alias,owners,reserved,line,solid,rect,circle,dot,repeat,spin,transform,thin,flip,folder,person,monitor,star,lock,plus,history,settings,web,slash,grid,mouse,keys,cloud,eye,refresh,arrowDown,caret,pic,clip,game,printer,controls}){
 const art=(names,shape)=>icon('actions',names,shape)
 art('gps',circle(12,12,7.3)+dot(12,12,2.4)+line('M12 2v3M12 19v3M2 12h3M19 12h3'))
 art('map-symbolic',line('M2.5 6l6-3 7 3 6-3v15l-6 3-7-3-6 3ZM8.5 3v15M15.5 6v15'))
 art('add-placemark',line('M16.5 9.5Q16.5 14 9.5 21 2.5 14 2.5 9.5a7 7 0 0 1 14 0ZM15 18.5h7M18.5 15v7')+circle(9.5,9.5,2.4))
 art('mark-location',line('M19.5 9.75C19.5 15 13.3 21.5 12 21.5S4.5 15 4.5 9.75a7.5 7.5 0 0 1 15 0Z')+circle(12,9.75,2.65))
 // In Media Frame, "folder-image" is Media and "image" is Behaviour.
 art('image',rect(2.5,3.5,19,17,2.7)+line('M6.5 9h6M16.5 9h1M6.5 15h1M11.5 15h6')+circle(14.5,9,1.9)+circle(9.5,15,1.9))
 icon('panel','knotes-symbolic',line('M6 3h12q3 0 3 3v9l-6 6H6q-3 0-3-3V6q0-3 3-3ZM21 15h-4q-2 0-2 2v4M7.5 8h9M7.5 12h5'))
 icon('panel','kalarm-symbolic',circle(12,13,8)+line('M12 9v4l3 2M3 6l3-3m12 0 3 3M5.5 19 4 21m14.5-2 1.5 2'))
 art('edit-none-border',thin(rect(3.5,3.5,17,17,2.4))+slash)
 for(const [target,keys] of Object.entries({
  'bookmarks-symbolic':'bookmarks','preferences-desktop-gaming-symbolic':'preferences-desktop-gaming',
  'go-home':'home','user-trash-symbolic':'trash-empty','document-open-recent':'folder-open-recent edit-undo-history',
  'mail-attachment-symbolic':'mail-attachment','mail-replied-symbolic':'mail-replied','user-symbolic':'user',
  'window-symbolic':'window','view-visible':'password-show-on','view-hidden':'password-show-off view-visible-off',
  'view-list-icons':'view-app-grid-symbolic show-grid','preferences-desktop-navigation':'compass',
  'zoom-in':'zoom-in-large view-zoom-in-symbolic','zoom-out':'zoom-out-large view-zoom-out-symbolic',
  'view-more':'view-more-horizontal-symbolic','go-previous':'pan-start-symbolic pan-end-symbolic-rtl',
  'go-next':'pan-end-symbolic pan-start-symbolic-rtl','go-first':'go-last-rtl-symbolic go-last-symbolic-rtl',
  'go-last':'go-first-rtl-symbolic go-first-symbolic-rtl','view-filter':'dialog-filters',
  'preferences-desktop-wallpaper':'show-background','applications-utilities-symbolic':'tools',
  'preferences-desktop-font':'dialog-text-and-font font-select-symbolic','preferences-desktop-animations':'show-all-effects special-effects-symbolic',
  'preferences-desktop-color':'color-select-symbolic palette-symbolic','view-split-left-right':'view-dual-symbolic',
  'edit-find':'file-search-symbolic','preferences-desktop-keyboard':'dialog-input-devices',
  'view-calendar':'change-date-symbolic','applications-development-symbolic':'format-text-code',
  'view-task':'view-tasks-all-symbolic','document-export':'export-symbolic',
  'document-open-folder':'system-file-manager-symbolic','system-run':'dialog-scripts',
  'preferences-plugin':'extension-symbolic','dialog-warning':'messagebox_warning',
  'mail-message-new':'message-new','edit-redo':'mail-forward mail-forwarded',
  'edit-undo':'mail-reply-sender mail-reply-author','preferences-system-backup':'backup'
 }))alias(target,keys)
 // The alignment line stays on a whole-pixel axis at 24 px.
 for(const [axis,labels] of [['horizontal',['left','center','right']],['vertical',['top','center','bottom']]]){
   for(const [i,side] of labels.entries()){
     const key='align-'+axis+'-'+side
     let shape=line('M3 3v18')+rect(6.5,5,14.5,5,1.35)+rect(6.5,14,9,5,1.35)
     if(i===1)shape=line('M12 2v3M12 10v4M12 19v3')+rect(3,5,18,5,1.35)+rect(6,14,12,5,1.35)
     if(i===2)shape=flip(shape)
     art(key+' object-'+key+'-calligra',axis==='horizontal'?shape:spin(shape,90))
   }
 }
 const fit=line('M3 4v16M21 4v16M6.5 12h11M10 8.5 6.5 12l3.5 3.5M14 8.5l3.5 3.5-3.5 3.5')
 art('panel-fit-width zoom-fit-width view-zoom-fit-width-symbolic',fit)
 art('panel-fit-height zoom-fit-height view-zoom-fit-height-symbolic',spin(fit,90))
 const contextArrow=line('M8 3Q5 3 5 6v3q0 3-3 3 3 0 3 3v3q0 3 3 3M10 12h11m-5-5 5 5-5 5')
 art('go-next-context',contextArrow)
 art('go-previous-context',flip(contextArrow))
 art('financial-investments',line('M3 3v16a2 2 0 0 0 2 2h16M7 14l4-5 4 3 6-8M15.5 4H21v5.5'))
 art('financial-report',rect(3.5,2.5,17,19,2.5)+line('M8 17v-4M12 17V7M16 17v-7'))
 art('widget-alternatives',rect(3,3,7,7,1.8)+circle(17.5,6.5,3.8)+rect(14,14,7,7,1.8)+line('M3 17.5h7M6.5 14v7'))
 art('drag-handle-symbolic',repeat(6,i=>dot(9+(i%2)*6,5+Math.floor(i/2)*7,1.45)))
 art('key-enter',line('M21 5v8q0 2-2 2H3M9 9l-6 6 6 6'))
 art('view-private',circle(7,16,3.5)+circle(17,16,3.5)+line('M10.5 16h3M2 9.5h20M5.5 9.5l2-6 4.5 1 4.5-1 2 6'))
 const book=line('M12 6Q7 3 2 4v15q5-1 10 2 5-3 10-2V4q-5-1-10 2v14')
 art('view-readermode documentation',book)
 art('view-readermode-active',book+thin(line('M5.5 9h3M5.5 13h3M15.5 9h3M15.5 13h3')))
 art('tools-report-bug',rect(6,6.5,12,14,5)+line('M9 6.5 7 3m8 3.5L17 3M6 10l-3-2m3 6H2m4 3-3 3m15-10 3-2m-3 6h4m-4 3 3 3M12 15v5'))
 art('tools-wizard',line('M3 18 15 6l3 3L6 21zM12 9l3 3M6 3v5M3.5 5.5h5M19 14v5M16.5 16.5h5')+dot(20.3,3.8))
 art('password-generate',line('M4 13a5 5 0 1 1 6 7 5 5 0 0 1-6-7ZM12 12l9-9M16 8l3 3M19 5l2 2')+dot(7.5,16.5))
 art('password-copy',rect(7,8,14,12,2.4)+line('M3 15V6q0-2 2-2h10')+repeat(3,i=>dot(10.3+i*3.7,14,.98)))
 art('cloud-download',line('M7 17a4.8 4.8 0 0 1-.7-9A6.2 6.2 0 0 1 18.5 9a4 4 0 0 1-1 8M12 11v10M8.8 18l3.2 3 3.2-3'))
 art('cloud-upload',line('M7 17a4.8 4.8 0 0 1-.7-9A6.2 6.2 0 0 1 18.5 9a4 4 0 0 1-1 8M12 21V11M8.8 14l3.2-3 3.2 3'))
 art('call-start',line('M3 6q0-3 3-3h2l2 5-2 2q2 4 6 6l2-2 5 2v2q0 3-3 3Q5 19 3 6Z'))
 art('call-stop call-end-symbolic',line('M2 15v-3q10-10 20 0v3h-5.5l-1-3q-3.5-1.6-7 0l-1 3Z'))
 art('call-voicemail',circle(6,12,4)+circle(18,12,4)+line('M6 16h12'))
 art('object-rotate-left image-rotate-left-symbolic',line('M3 10a9 9 0 1 1 1 7M3 4v6h6'))
 art('object-rotate-right image-rotate-right-symbolic',line('M21 10a9 9 0 1 0-1 7M21 4v6h-6'))
 const flag=line('M5 21V4q3-2 7 0t7 0v10q-3 2-7 0t-7 0')
 art('flag mail-flag',flag)
 for(const [i,color] of ['red','yellow','green','blue','black'].entries())art('flag-'+color,flag+repeat(i+1,j=>dot(8+j*3,20,.96)))
 art('view-media-equalizer',line('M3 10v4M7.5 5v14M12 8v8M16.5 3v18M21 9v6'))
 art('view-barcode',line('M3 5v14M7 5v14M12 5v14M15 5v14M21 5v14'))
 art('view-barcode-qr',rect(3,3,6.5,6.5,1.2)+rect(14.5,3,6.5,6.5,1.2)+rect(3,14.5,6.5,6.5,1.2)+line('M14.5 15h2v3M21 14v1M21 19v2h-2M14 21h.5'))
 art('plasma-browser-integration',web)
 // Faces share a rim and a baseline. Each expression has its own mouth and eyes.
 const frame=circle(12,12,9.5),eyes=dot(8.5,10)+dot(15.5,10),smile=line('M8.5 15q3.5 4 7 0'),sad=line('M9 17q3-4 6 0')
 const flat=line('M9 16h6'),closed=line('M6.5 10q2 2 4 0M13.5 10q2 2 4 0'),o=circle(12,16,1.95)
 const shades=thin(line('M5.5 8.5h5v2q0 3-5 1ZM13.5 8.5h5v3q-5 2-5-1ZM10.5 9.5h3'))
 const heart=solid('M8.3 13 5.7 10a1.75 1.75 0 0 1 2.6-2.3A1.75 1.75 0 0 1 11 10Z')
 const grin=line('M7.5 14h9a4.65 4.65 0 0 1-9 0Z')
 const hug=line('M4 13q-4 3 2 6l3 1q2-1 0-3Z')
 const faces={
  angry:eyes+sad+thin(line('M6.5 6.7 10 8M14 8l3.5-1.3')),
  clown:dot(8,9)+dot(16,9)+circle(12,12,1.7)+line('M7 15q5 6 10 0'),
  confused:eyes+line('M8.5 16l2-1 3 2 2-1.5'),cool:shades+smile,
  crying:closed+sad+line('M6.5 13v2M17.5 13v2'),embarrassed:closed+flat+dot(6.5,13,.85)+dot(17.5,13,.85),
  glasses:circle(8,10,2.25)+circle(16,10,2.25)+line('M10.5 10h3')+smile,
  'in-love':heart+flip(heart)+smile,kiss:closed+line('M10 14h4l-2 2 2 2h-4'),
  laughing:closed+grin,ninja:line('M3 8h18M3 13h18')+eyes,pirate:dot(8,10)+line('M10 3l10 14')+solid('M12 8h6v2a3 3 0 0 1-6 0Z')+smile,
  plain:eyes+flat,quiet:eyes+line('M8 16h8M12 13v6'),raspberry:eyes+line('M8 14h8M10 14v2a2 2 0 0 0 4 0v-2'),
  sad:eyes+sad,sick:closed+line('M9 16h5l4 4'),sleeping:closed+o,'smile-grin':eyes+grin,
  smirk:eyes+line('M9 16q5 1 7-2'),surprise:eyes+o,uncertain:eyes+line('M9 17l6-2M14 7l3-1'),
  wink:dot(8.5,10)+line('M14 10h3')+smile,worried:eyes+sad+thin(line('M6 7.5 9 6M15 6l3 1.5')),
  yawn:line('M6.5 11q2-3 4 0M13.5 11q2-3 4 0')+circle(12,16,2.55)
 }
 for(const [name,face] of Object.entries(faces))art('face-'+name,frame+face)
 art('face-angel',line('M5 8a8.6 8.6 0 1 0 14 0')+rect(5,2,14,3,1.5)+eyes+smile)
 art('face-devilish',line('M4 9 3 3l5 2q4-2 8 0l5-2-1 6a9 9 0 1 1-16 0Z')+eyes+smile)
 const embrace=frame+eyes+line('M10 14q2 3 5 .5')+hug
 art('face-hug-left',embrace)
 art('face-hug-right',flip(embrace))
 art('drink-martini',line('M3 4h18l-9 10ZM12 14v7M8 21h8M8 9h8'))
 art('drink-beer',rect(4,4,12,17,2.5)+line('M16 8h2q3 0 3 3v2q0 3-3 3h-2M8 9v7M12 9v7'))
 art('food-cake',rect(3,10,18,11,2)+line('M7 10V6m5 4V6m5 4V6M3 14q3 4 6 0 3 4 6 0 3 4 6 0')+dot(7,3)+dot(12,3)+dot(17,3))

 // Colour, opacity and fill alone cannot encode these commands in a mask.
 const shade=shape=>'<g opacity="0.32">'+shape+'</g>'
 const page=rect(3.5,3.5,17,17,2.4)
 const amt=rect(2.5,5,19,14,2.5)+circle(12,12,3)+dot(6.3,12,.9)+dot(17.7,12,.9)
 const bars=repeat(3,i=>rect(3.5+i*6.5,13-i*4,4,7+i*4,1.25))
 const drop=line('M12 2Q5 10 5 14a7 7 0 0 0 14 0Q19 10 12 2Z')
 const news=rect(3,3,18,18,2.5)+line('M7 7h10M7 11h10M7 15h3')
 const mail=rect(2.5,4,19,16,2.5)+line('M3 6l9 6 9-6')
 const special={
    'news-subscribe view-pim-news':news+line('M13 16h5M15.5 13.5v5'),'news-unsubscribe':news+line('M13 16h5'),
    'mail-meeting-request-reply':mail+line('M15 16H9l2-2M9 16l2 2'),
    'mail-signature-unknown':line('M12 2l8.5 3v6q0 7-8.5 11Q3.5 18 3.5 11V5ZM9.5 9a2.5 2.5 0 1 1 4 2l-1.5 1.5v.5')+dot(12,16.3),
    'view-financial-category':amt,'view-financial-category-expense view-categories-expenditures':line('M4 20 20 4M9 4h11v11'),
    'view-financial-category-income view-categories-incomes':line('M20 4 4 20M4 9v11h11'),'financial-categories':bars,
    'pixelart-trace':thin(repeat(9,i=>rect(3+(i%3)*6.5,3+Math.floor(i/3)*6.5,5,5,.9)),1.4)+solid('M3 16h5v5H3ZM9.5 9.5h5v5h-5ZM16 3h5v5h-5Z'),
    'antivignetting':page+circle(12,12,5.25),'paint-swatch':rect(3,3,7,18,2)+line('M10 10l6-6 4 4-10 10M16 14h5v7H7')+dot(6.5,17),
    'paint-solid':page+shade(solid('M4 4h16v16H4Z')),'filename-moodbar':line('M3 10v4M6.6 6v12M10.2 9v6M13.8 3v18M17.4 7v10M21 10v4'),
    'kdenlive-add-color-clip':page+line('M8 12h8M12 8v8'),
    'colors-chromared':drop+thin(line('M10 17v-6h2.5a1.5 1.5 0 0 1 0 3H10m2 0 2.5 3'),1.4),
    'colors-chromagreen':drop+thin(line('M14.5 12a3.1 3.1 0 1 0 0 4v-2H12'),1.4),
    'colors-chromablue':drop+thin(line('M10 17v-6h2.5a1.5 1.5 0 0 1 0 3H10m2.5 0a1.5 1.5 0 0 1 0 3H10'),1.4),
    'color-picker-grey':drop+shade(solid('M5 14h14a7 7 0 0 1-14 0Z')),
    'kr_syncbrowse_on':refresh,'kr_syncbrowse_off':refresh+slash,
    'mode1':rect(3,3,18,18,2.5)+line('M9 3v18')+shade(solid('M3 4H9V20H3Z')),
    'mode2':rect(3,3,18,18,2.5)+line('M15 3v18')+shade(solid('M15 4H21V20H15Z')),
    'irc-remove-operator':circle(10,8,4)+line('M3 21v-2q0-4 5-4h3q2 0 3 1M16 12h6'),
    'run-build-install-root':rect(3,11,18,10,2.5)+line('M7 11V8a5 5 0 0 1 10 0v3M12 14v4M10 16l2 2 2-2'),
    'meeting-participant-request-response':circle(8,7.5,4)+line('M2 21v-2q0-4 5-4h3q4 0 4 4v2M15.5 8a3 3 0 1 1 4 3L18 12v1')+dot(18,16.5),
    'media-default-track':line('M9 17V5l11-2v12M9 9l11-2')+circle(6,17,3)+circle(17,15,3),
    'new-audio-alarm':circle(10,13,7)+line('M10 9v4l3 1M3 6l3-3M17 7q3 4 1 8M20 5q4 6 1 12'),
    'path-mask-edit':rect(3,3,13,13,2)+circle(15,15,6.5)+shade(solid('M9 16Q8 8 16 9v7Z')),
    'format-border-set-none gnumeric-format-border-none':shade(page+line('M12 4v16M4 12h16'))+line('M4 4l16 16'),
    'gnumeric-object-checkbox':page+line('M7.5 12l3.5 3.5 6-7'),
    'format-text-lowercase':line('M10 17v-8M10 13a4 4 0 1 0 0 .1M14 4v13M14 13a4 4 0 1 0 0-.1')
 }
 for(const [keys,shape] of Object.entries(special))art(keys,shape)

 // Prefer a native Saiko T1 equivalent for aliases. Keep the specific geometry
 // of each specialist tool where there is no equivalent in the core set.
 const mapping=JSON.parse(readFileSync(new URL('./kde-controls.json',import.meta.url)))
 const paths=JSON.parse(readFileSync('kde-paths.json'))
 for(const [source,names] of Object.entries(mapping)){
   if(source.startsWith('@'))alias(source.slice(1),names)
   else {
     const d=paths[source]
     if(!d||!d.startsWith('M'))throw Error('Missing mask '+source)
     const shade=paths[source+'#underlay']
     const underlay=shade?'<g opacity="0.32">'+solid(shade)+'</g>':''
     icon(source.startsWith('apps/')?'panel':'actions',names,underlay+solid(d))
   }
 }
}
