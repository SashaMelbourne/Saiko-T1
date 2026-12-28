import {menus, symbols} from './launchers.mjs'
// Additional KDE names found in the installed KCM, applet and icon metadata.
// Keep regular launchers and named states separate from symbolic requests.
export function extendSystem({icon,alias,owners,reserved,line,solid,rect,circle,dot,repeat,spin,transform,thin,flip,folder,person,monitor,star,lock,plus,history,settings,web,person2,slash}) {
 const art=(names,shape,section='actions')=>icon(section,names,shape)
 const names=(target,extras)=>{
   const id=owners.get(target)||owners.get(target+'-symbolic')
   if(!id)throw Error('Missing system drawing '+target)
   for(const name of extras.split(/\s+/).filter(Boolean)){
     if(owners.has(name)||reserved.has(name)) {
       if(!name.endsWith('-symbolic')&&!owners.has(name+'-symbolic'))alias(id,name+'-symbolic')
       continue
     }
     if(owners.has(name+'-symbolic')&&owners.get(name+'-symbolic')!==id)throw Error('Conflicting state '+name)
     alias(id,name)
   }
 }
 const map=table=>{for(const [target,keys] of Object.entries(table))names(target,keys)}
 const small=(g,s=.72,x=0,y=0)=>transform(thin(g,1.65/s),'translate('+x+' '+y+') scale('+s+')')
 const box=rect(2.5,4,19,16,2.4)
 const puzzle=line('M3 5h6a3 3 0 1 1 6 0h4v5a3 3 0 1 1 0 6v5h-5a3 3 0 1 0-6 0H3v-6a3 3 0 1 0 0-6Z')
 const server=rect(3,3,18,8,2)+rect(3,13,18,8,2)+dot(7,7)+dot(7,17)+line('M12 7h5M12 17h5')
 const stack=thin(line('M4 6q0-4 8-4t8 4v12q0 4-8 4t-8-4ZM4 6q0 4 8 4t8-4M4 12q0 4 8 4t8-4'))
 const branch=line('M6 7v10M6 14q12 0 12-6')+circle(6,5,2.25)+circle(18,6,2.25)+circle(6,19,2.25)
 const plasma=transform(solid(symbols['start-here-kde']),'scale(.1875)')
 const globe=small(web,.77,-.5,-.5)
 const book=line('M12 6Q8 3 2 4v15q5-1 10 2 5-3 10-2V4q-6-1-10 2v14')
 const shield=line('M12 2l8.5 3v6q0 7-8.5 11Q3.5 18 3.5 11V5Z')
 const cube=line('M12 2l9 5v10l-9 5-9-5V7ZM3 7l9 5 9-5M12 12v10')
 const touch=line('M6 14l-2-2q-3-1-2 2l5 7h11q3-6 2-10l-8-3V4a2 2 0 0 0-4 0v11')
 const ram=thin(rect(2,5,20,13,2)+repeat(3,i=>rect(5+i*5,8,3,5,.65))+repeat(5,i=>line('M'+(6+3*i)+' 16v4')))
 for(const [id,d] of Object.entries(symbols)){
   // Keep KDE's action glyph (kde-symbolic) separate from the Plasma button.
   const keys=[id,...menus[id].aliases.filter(k=>k!=='kde')]
   if(id==='start-here-kde')keys.push('start-here-symbolic','plasmashell','preferences-system-splash')
   art(keys.join(' '),id==='start-here-kde'?plasma:transform(solid(d),'scale(.1875)'))
 }
 art('krunner',box+line('M6 9l3 3-3 3M12 15h5'))
 art('ktip',line('M9 17q0-2-2-4a7 7 0 1 1 10 0q-2 2-2 4ZM10 21h4'))
 art('kwin',rect(3,3,18,12,2)+line('M3 7h18M7 19h10M11 15v4M3 21l3-3M21 21l-3-3'))
 art('wayland',circle(12,12,9.5)+line('M6 8l3 9 3-7 3 7 3-9'))
 art('xorg',circle(12,12,8.5)+line('M4 2l16 20M4 22L20 2'))
 art('accessories-dictionary folder-book-symbolic',book)
 art('color-picker',line('M5 15l9-10 5 5L9 20H4ZM12 4l8 8M16 5l2-2q3-2 3 2l-2 2M8 12l4 4'))
 art('distribute-horizontal-x',line('M2 5v14M22 5v14')+rect(6,7,4,10,1)+rect(14,7,4,10,1))
 art('filename-divider',line('M12 3v18M3 12h5M16 12h5'))
 art('object-group',thin(rect(3,3,18,18,2)+rect(6,6,8,7,1)+line('M10 15v3h8v-8h-2')))
 art('lighttable',rect(3,4,18,16,2)+line('M12 4v16M4 16l4-5 4 5m2-2 3-4 4 5'))
 art('fork preferences-git folder-git-symbolic',branch)
 art('fifteenpuzzle',thin(repeat(8,i=>rect(3+i%3*6.5,3+Math.floor(i/3)*6.5,4.8,4.8,.85)),1.28))
 art('tools-check-spelling',line('M2 16L8 3l6 13M4 12h8M12 18l3 3 7-8'))
 art('preferences-desktop-gestures-screenedges',rect(3,3,18,18,2)+line('M7 3v18M17 9l-3 3 3 3M14 12h7'))
 art('preferences-desktop-gestures-touch',touch+line('M15 5h6l-2.6-2.6M21 5l-2.6 2.6'))
 alias('input-touchscreen','preferences-desktop-touchscreen')
 art('preferences-desktop-tablet',thin(rect(3,4,17,16,2)+line('M8 16l2-5L19 2l3 3-9 9ZM7 8v3')))
 art('preferences-desktop-thunderbolt',line('M14 2L4 14h7l-1 8 10-13h-7Z'))
 art('preferences-desktop-font-installer',line('M2 18L8 4l6 14M4 14h8M18 10V3M15 7l3 3 3-3M15 15h7'))
 art('preferences-desktop-filetype-association',line('M13 21H5V3h9l5 5v4M13 3v6h6M9 13h3M9 17h2M15 17l2 2 5-6'))
 art('preferences-security-firewall',thin(shield+line('M4 9h16M5 14h14M11 5v4M8 9v5M16 9v5M12 14v5')))
 art('preferences-system-network-connection',circle(5,12,3)+circle(19,5,3)+circle(19,19,3)+line('M8 11l8-5M8 13l8 5'))
 art('preferences-system-tabbox',rect(3,4,18,16,2.5)+line('M3 9h18M10 4v5M7 14h10M14 11l3 3-3 3'))
 art('preferences-web-browser-shortcuts',globe+line('M14 20l7-7M15 13h6v6'))
 art('preferences-system-network-server',server)
 art('preferences-system-network-iscsi server-database network-server-database',stack)
 art('preferences-virtualization-container yast-docker',cube)
 art('preferences-plugin yast-addon-extension plugins kt-plugins libpeas-plugin subsystem',puzzle)
 art('preferences-web-browser-cookies',line('M21 11a9 9 0 1 1-9-8q-1 5 4 5 0 4 5 3Z')+dot(7,11)+dot(12,16)+dot(15,13))
 art('preferences-web-browser-adblock',line('M8 2h8l6 6v8l-6 6H8l-6-6V8ZM8 12h8'))
 art('preferences-web-browser-cache',globe+small(history,.55,10,10))
 art('preferences-system-windows-move',line('M12 2v20M2 12h20M9 5l3-3 3 3M5 9l-3 3 3 3M9 19l3 3 3-3M19 9l3 3-3 3'))
 art('memory',ram,'devices')
 art('network-card',box+line('M6 8h12v6h-3v2H9v-2H6ZM9 8v3M12 8v3M15 8v3'),'devices')
 art('scanner preferences-devices-scanner',rect(2,13,20,7,2)+line('M3 13l4-9 14 6M6 17h8')+dot(18,17),'devices')
 const nfc=rect(3,3,18,18,4)+line('M8 16V8l8 8V8')
 art('network-nfc',nfc,'devices')
 art('network-nfc-inactive',nfc+slash,'devices')
 map({
  'preferences-desktop-activities':'activities org.kde.plasma.activitybar org.kde.plasma.showActivityManager',
  'preferences-desktop-emoticons-symbolic':'face-smile-big face-smile',
  'view-calendar':'office-calendar financial-schedule',
  'preferences-system-performance':'ksysguardd org.kde.plasma.systemloadviewer',
  'audio-card-symbolic':'audio-card','audio-input-microphone-symbolic':'audio-input-microphone microphone',
  'media-flash-symbolic':'media-flash-smart-media',
  'phone-symbolic':'phone-apple-iphone-symbolic multimedia-player-apple-ipod-touch-symbolic',
  'uav-symbolic':'uav uav-quadcopter','document-share':'preferences-system-network-sharing preferences-system-network-share preferences-system-network-share-windows',
  'folder-symbolic':'org.kde.plasma.folder stock_folder','preferences-desktop-virtual':'org.kde.plasma.pager',
  'folder-music-symbolic':'library-music emblem-music-symbolic podcast-amarok',
  'view-filter':'preferences-desktop-filter','kmenuedit-symbolic':'preferences-desktop-menu-edit',
  'preferences-system-network':'preferences-system-network-dsl preferences-system-network-ldap preferences-system-network-nis',
  'preferences-desktop-sound':'preferences-desktop-text-to-speech','view-list-tree':'preferences-devices-tree',
  'preferences-desktop-font':'yast-fonts','preferences-desktop-locale':'amarok_change_language yast-language',
  'preferences-system-services':'kded5 yast-services-manager yast-sysconfig','preferences-desktop-plasma-theme':'gtkconfig kde-gtk-config preferences-gtk-config plasmagik',
  'preferences-system-login':'ksmserver preferences-system-startup yast-users',
  'preferences-security':'preferences-security-apparmor preferences-security-kerberos preferences-web-browser-ssl certificate-server yast-apparmor yast-auth-client yast-kerberos-server yast-ldap-kerberos yast-security yast-security-group yast-sudo',
  'preferences-security-firewall':'yast-firewall','preferences-devices-cpu':'preferences-system-linux yast-kernel',
  'document-properties':'preferences-document preferences-releasenotes yast-release-notes yast-hwinfo',
  'view-list-details':'preferences-log yast-journal yast-messages','preferences-desktop-mouse':'preferences-scroll',
  'preferences-system-power-management':'preferences-system-network-wakeonlan yast-wol',
  'network-vpn':'preferences-system-network-vpn yast-vpn','preferences-system-tabbox':'preferences-tabs',
  'preferences-system-windows':'preferences-virtualization-vm yast-vm-group',
  'window-new':'preferences-virtualization-vm-new preferences-virtualization-vm-install yast-create-new-vm yast-vm-install',
  'edit-move':'preferences-virtualization-vm-migrate yast-vm-migrate','preferences-system-users':'preferences-web-browser-identification',
  'applications-development-symbolic':'preferences-web-browser-stylesheets','bluetooth':'preferences-system-bluetooth-battery-symbolic',
  'preferences-system-network-server':'yast-host yast-network-group yast-instserver yast-ldap-server yast-nis-server yast-iscsi-server',
  'preferences-system-network-ethernet':'yast-lan yast-dsl yast-iscsi-client yast-ldap-client yast-nis yast-fcoe',
  'drive-harddisk-symbolic':'drive-harddisk-ieee1394-symbolic yast-disk yast-snapper',
  'drive-optical-symbolic':'media-optical-bd-symbolic media-optical-cd-audio-symbolic media-optical-dvd-symbolic preferences-devices-drive-optical-check yast-checkmedia',
  'preferences-system-network-sharing':'yast-nfs yast-nfs-server yast-samba-client yast-samba-server yast-remote',
  'preferences-system-network-proxy':'yast-proxy','preferences-devices-scanner':'yast-scanner','preferences-devices-printer':'yast-printer',
  'preferences-system-time':'clock yast-timezone yast-ntp-client','preferences-devices-tree':'yast-device-tree',
  'preferences-desktop-keyboard':'yast-keyboard','preferences-desktop-peripherals':'yast-hardware-group',
 })
 // Categories and special folders. Preserve the PNG for non-symbolic requests.
 art('applications-education-mathematics',line('M3 7h7M6.5 3.5v7M14 7h7M4 15l5 5M4 20l5-5M14 16h7M14 20h7'))
 art('applications-engineering',line('M4 20l8-15 8 15M4 13q8 6 16 0')+circle(12,4,2))
 art('folder-language-symbolic applications-education-language',line('M2 5h12M8 5V2M11 5q0 7-8 12M5 8q1 4 5 6M11 21l5-12 6 12M13 18h7'))
 art('folder-chart-symbolic',line('M3 3v18h18M8 16v-5M13 16V6M18 16V9'),'places')
 art('folder-important-symbolic',folder+line('M12 10v3')+dot(12,16),'places')
 art('folder-templates-symbolic',line('M9 17H3V3h12v3M9 8h12v13H9Z'),'places')
 art('folder-android-symbolic',line('M2 16a10 10 0 0 1 20 0ZM6 7L4 3M18 7l2-4')+dot(8,12)+dot(16,12),'places')
 const inbox=line('M3 13l3-9h12l3 9v7H3ZM3 13h5l2 3h4l2-3h5')
 const outbox=line('M3 13h5l2 3h4l2-3h5v7H3ZM12 11V2M8 6l4-4 4 4')
 art('mail-folder-inbox mail-inbox-symbolic',inbox,'places')
 art('mail-folder-outbox mail-outbox-symbolic',outbox,'places')
 map({
  'applications-science-symbolic':'applications-education-science','view-more':'applications-other-symbolic',
  'preferences-plugin':'folder-extension-symbolic yast-addon','applications-system-symbolic':'yast-system-group',
  'applications-utilities-symbolic':'yast-misc-group','dialog-question':'yast-support yast-support-group',
  'preferences-desktop-sound':'yast-sound','view-sync':'yast-alternatives','system-run':'yast-bootloader',
  'system-upgrade':'yast-update yast-update-online','configure':'yast-autoyast yast-update-online-configuration',
  'preferences-system-network-server':'yast-dhcp-server yast-dns-server yast-ftp-server yast-http-server yast-slp-server yast-tftp-server',
  'preferences-virtualization-container':'repository folder-appimage-symbolic folder-deb-symbolic folder-flatpak-symbolic folder-rpm-symbolic folder-snap-symbolic folder-tar-symbolic yast-software-group yast-sw_source',
  'folder-symbolic':'folder-black-symbolic folder-brown-symbolic folder-cyan-symbolic folder-green-symbolic folder-grey-symbolic folder-magenta-symbolic folder-orange-symbolic folder-red-symbolic folder-violet-symbolic folder-yellow-symbolic',
  'folder-cloud-symbolic':'folder-dropbox-symbolic folder-gdrive-symbolic folder-onedrive-symbolic folder-owncloud-symbolic',
  'folder-documents-symbolic':'folder-text-symbolic folder-txt-symbolic folder-log-symbolic folder-notes-symbolic folder-sign-symbolic',
  'folder-pictures-symbolic':'folder-image-symbolic folder-images-symbolic folder-picture-symbolic folder-comic-symbolic',
  'folder-publicshare-symbolic':'folder-image-people-symbolic','folder-music-symbolic':'folder-sound-symbolic folder-podcast-symbolic',
  'folder-locked-symbolic':'folder-encrypted-symbolic folder-root-symbolic','folder-videos-symbolic':'folder-video-symbolic',
  'folder-remote-symbolic':'folder-html-symbolic folder_html-symbolic org.xfce.gigolo',
  'folder-book-symbolic':'folder-library-symbolic','user-trash-symbolic':'folder-trash-symbolic',
  'user-desktop-symbolic':'folder-desktop-symbolic','preferences-desktop-activities':'folder-activities-symbolic',
  'applications-development-symbolic':'folder-development-symbolic folder-java-symbolic folder-script-symbolic',
  'applications-games-symbolic':'folder-games-symbolic folder-godot-symbolic','bookmarks-symbolic':'folder-bookmark-symbolic user-bookmarks-symbolic',
  'document-decrypt':'folder-unlocked-symbolic folder-decrypted-symbolic',
  'document-print':'folder-print-symbolic','document-send':'mail-folder-sent','mail-unread':'yast-mail folder-mail-symbolic',
  'preferences-system-network-iscsi':'folder-database-symbolic','preferences-desktop-color':'folder-paint-symbolic folder-design-symbolic',
  'document-edit':'folder-drawing-symbolic','docker-desktop-symbolic':'folder-docker-symbolic',
  'configure-toolbars':'folder-build-symbolic','dialog-warning':'folder-crash-symbolic',
  'accessories-calculator-symbolic':'folder-calculate-symbolic','preferences-desktop-display':'folder-presentation-symbolic',
  'edit-find':'folder-saved-search-symbolic','document-open-recent':'folder-temp-symbolic folder-open-recent-symbolic',
  'insert-table':'folder-table-symbolic','preferences-system-windows':'folder-windows-symbolic folder-mac-symbolic',
  'preferences-virtualization-container-symbolic':'folder-blender-symbolic'
 })
 const family=(prefix,table)=>{
   for(const [target,ids] of Object.entries(table))names(target,ids.split(' ').map(id=>prefix+id).join(' '))
 }
 family('preferences-system-network-server-',{
  'preferences-system-network-server':'boot dhcp dns ftp installation ldap nis slp',
  'preferences-system-network-iscsi':'iscsi','preferences-security':'kerberos',
  'mail-unread':'mail','document-share':'share share-windows','preferences-system-network':'web'
 })
 // Status icons and file overlays.
 const state=(n,g)=>art(n,g,'status')
 const warn=g=>'<g class="ColorScheme-NegativeText" stroke="currentColor">'+g+'</g>'
 const good=g=>'<g class="ColorScheme-PositiveText" stroke="currentColor">'+g+'</g>'
 const alert=line('M19 12v5')+dot(19,20.5)
 const half=star+solid('M12 2.5L9 8.8 2.3 9.8l4.9 4.7L6 21.2l6-3.2Z')
 const wrap=line('M3 5h18M3 11h14a3 3 0 0 1 0 6h-6m3-3-3 3 3 3M3 17h3')
 state('view-wrapped-symbolic text-wrap',wrap)
 state('view-wrapped-symbolic-rtl',flip(wrap))
 state('semi-starred rating-half',half)
 state('semi-starred-rtl semi-starred-symbolic-rtl rating-half-rtl',flip(half))
 state('appointment-missed-symbolic',small(history,.75,0,0)+warn(line('M15 15l6 6M21 15l-6 6')))
 state('appointment-soon-symbolic',small(history,.75,0,0)+alert)
 state('mail-attachment-symbolic',line('M17 7l-8 8a2 2 0 1 0 3 3l8-8a4.25 4.25 0 1 0-6-6l-9 9a5.5 5.5 0 0 0 8 8l7-7'))
 state('user-status-pending-symbolic pidgin-tray-pending',small(person,.74,-.5,1.4)+small(history,.51,10.5,10.5))
 state('user-not-tracked-symbolic',person+slash)
 state('software-updates-additional',circle(12,12,9.3)+line('M7 12h10M12 7v10'))
 state('software-updates-important',circle(12,12,9.3)+warn(line('M12 6v7')+dot(12,17)))
 state('software-updates-security',shield+line('M12 7v7M9 11l3 3 3-3'))
 state('software-updates-release',circle(12,12,9.3)+line('M12 6v11M7.5 11L12 6l4.5 5'))
 state('media-playlist-consecutive-symbolic',line('M3 6h18l-3-3M21 6l-3 3M3 12h10M3 18h10'))
 state('media-playlist-consecutive-symbolic-rtl',line('M21 6H3l3-3M3 6l3 3M21 12H11M21 18H11'))
 state('media-playlist-repeat-symbolic-rtl',line('M21 10V9q0-3-3-3H4l3-3M4 6l3 3M3 14v1q0 3 3 3h14l-3-3M20 18l-3 3'))
 state('media-playlist-repeat-song-symbolic-rtl',thin(line('M21 10V9q0-3-3-3H4l3-3M4 6l3 3M3 14v1q0 3 3 3h14l-3-3M20 18l-3 3M10 11l2-2v6')))
 state('media-playlist-shuffle-symbolic-rtl',flip(line('M3 6h2q3 0 6 6t6 6h4l-3-3m0 6 3-3M3 18h2q2 0 4-3M14 9q1-3 4-3h3l-3-3m0 6 3-3')))
 state('emblem-readonly',line('M2 12q10-15 20 0-10 15-20 0Z')+circle(12,12,3))
 state('emblem-unmounted',circle(12,12,9)+line('M7 12h10'))
 state('emblem-mounted',good(circle(12,12,9)+line('M7 13l5-6 5 6ZM7 16h10')))
 state('vcs-added emblem-added',good(circle(12,12,9)+small(plus,.72,3.36,3.36)))
 state('vcs-removed emblem-remove',warn(circle(12,12,9)+line('M7 12h10')))
 state('vcs-normal emblem-success installed',good(circle(12,12,9)+line('M7 12l3.5 3.5 6.5-7')))
 state('vcs-conflicting emblem-error',warn(circle(12,12,9)+line('M8.5 8.5l7 7M15.5 8.5l-7 7')))
 state('vcs-locally-modified',circle(12,12,9)+dot(12,12,3))
 state('vcs-locally-modified-unstaged',circle(12,12,9)+circle(12,12,3.2))
 state('package-broken',warn(line('M3 7l9-5 9 5v10l-9 5-9-5ZM3 7l7 4-2 4 5-1-1 8M21 7l-6 4')))
 state('package-installed-locked',small(cube,.7,0,0)+small(lock,.55,10,10))
 state('package-install',small(cube,.7,0,0)+good(line('M17 12v10M12 17h10')))
 state('package-remove',small(cube,.7,0,0)+warn(line('M12 17h10')))
 state('package-purge',small(cube,.7,0,0)+warn(line('M14 14l7 7M21 14l-7 7')))
 map({
  'date-time':'alarm-symbolic','user-identity-symbolic':'avatar-default-symbolic',
  'document-decrypt':'changes-allow-symbolic channel-insecure-symbolic emblem-encrypted-unlocked emblem-unlocked folder-edit-sign-decrypted',
  'document-encrypt':'changes-prevent-symbolic channel-secure-symbolic emblem-encrypted-locked emblem-locked package-available-locked folder-edit-sign-encrypt',
  'update-busy':'content-loading-symbolic image-loading-symbolic','update-none':'software-updates-inactive',
  'applications-education-language':'crow-translate-tray org.kde.CrowTranslate-tray',
  'edit-undo':'mail-replied-symbolic','user-available':'pidgin-tray-available',
  'user-away':'pidgin-tray-away pidgin-tray-xa','user-busy':'pidgin-tray-busy',
  'user-offline':'pidgin-tray-offline quassel_inactive','view-hidden':'pidgin-tray-invisible',
  'mail-unread-new':'pidgin-tray-email quassel_message','rotation-locked-landscape':'rotation-locked-symbolic',
  'folder-documents-symbolic':'emblem-documents-symbolic','folder-pictures-symbolic':'emblem-photos-symbolic',
  'folder-videos-symbolic':'emblem-videos-symbolic','document-share':'emblem-shared','view-sync':'emblem-synchronizing-symbolic',
  'configure':'emblem-system-symbolic','dialog-information':'emblem-information','dialog-question':'emblem-question',
  'dialog-warning':'emblem-warning','media-playback-pause':'emblem-pause','dialog-error':'emblem-unavailable',
  'software-updates-release':'package-upgrade package-upgrade-auto newer','system-upgrade':'package-downgrade software-updates-updates vcs-update-required',
  'document-open-recent':'outdated package-installed-outdated','vcs-normal':'package-installed-updated',
  'package-install':'package-install-auto package-new','package-remove':'package-remove-auto',
  'view-refresh':'package-reinstall','user-offline-symbolic':'noninstalled','preferences-virtualization-container':'package-available',
  'list-remove':'unrequired'
 })
 // Audio routes, display modes and Plasma applets.
 const panel=(n,g)=>art(n,g,'panel')
 panel('car',line('M3 11l3-7h12l3 7v7H3ZM3 11h18M5 18v2M19 18v2')+dot(7,14.5)+dot(17,14.5))
 panel('empty',rect(2,2,20,20,2))
 panel('handset',line('M4 3h4l2 5-3 3 6 6 3-3 5 2v4q-1 3-6 1A22 22 0 0 1 3 9Q1 4 4 3Z'))
 panel('hands-free',line('M3 13v-2a9 9 0 0 1 18 0v5q0 5-8 5')+rect(2,10,5,7,2)+rect(17,10,5,7,2)+dot(12,21,1.3))
 panel('org.kde.plasma.systemtray',rect(2,7,20,10,2.4)+line('M5 13l2.5-2.5L10 13')+dot(14,12)+dot(18,12))
 panel('org.kde.plasma.taskmanager',rect(2,4,20,16,2)+line('M2 14h20M6 17h1M11 17h1M16 17h1'))
 panel('org.kde.plasma.binaryclock',repeat(3,i=>circle(i*7+5,8,2.15)+circle(i*7+5,16,2.15))+dot(5,8,2)+dot(12,16,2)+dot(19,8,2))
 panel('osd-duplicate',rect(2,3,15,12,2)+line('M20 9q2 0 2 2v8q0 2-2 2H9q-2 0-2-2v-1'))
 const screens=rect(1.7,5,9,13,1.6)+rect(13.3,5,9,13,1.6)
 panel('osd-use-all',screens)
 panel('osd-sbs-left',screens+line('M8 11.5H4.5l2-2M4.5 11.5l2 2'))
 panel('osd-sbs-sright osd-sbs-right',screens+line('M16 11.5h3.5l-2-2M19.5 11.5l-2 2'))
 const turn=rect(3,8,12,13,2)+line('M7 4q13-5 14 9l-3-3M21 13l1.5-4')
 panel('osd-rotate-cw',turn)
 panel('osd-rotate-ccw',flip(turn))
 const up=rect(3,4,18,16,2)+line('M12 16V8M8 12l4-4 4 4')
 panel('osd-rotate-normal',up)
 panel('osd-rotate-flip',spin(up,180))
 panel('osd-shutd-screen',monitor+slash)
 panel('osd-shutd-laptop',rect(4,4,16,13,1.5)+line('M2 20h20')+slash)
 panel('org.kde.plasma.windowlist window-list',box+line('M3 9h18M7 13h10M7 16h6'))
 panel('preferences-system-windows-effect-contrast',circle(12,12,9.5)+solid('M12 2.5v19a9.5 9.5 0 0 0 0-19'))
 panel('preferences-system-windows-effect-translucency',circle(9,12,6.8)+circle(15,12,6.8))
 panel('preferences-system-windows-effect-blur',repeat(4,i=>repeat(4,j=>dot(4+5.3*i,4+5.3*j,1.9-i*.38))))
 panel('preferences-system-windows-effect-wobblywindows',line('M3 4C11 0 13 9 21 4V20C13 24 11 15 3 20Z'))
 panel('preferences-system-windows-effect-fallapart',line('M3 3h18v6l-7 2-1 5H3ZM18 13l4 4-4 4-4-4Z'))
 panel('preferences-system-windows-effect-mousemark',line('M3 3l14 7-7 2-2 7ZM14 15l6 6'))
 panel('org.kde.plasma.notes',line('M4 3h16v12l-6 6H4ZM14 21v-6h6M8 8h8M8 12h5'))
 panel('org.kde.plasma.comic',line('M3 4h18v13H10l-5 4v-4H3Z')+dot(8,10)+dot(12,10)+dot(16,10))
 panel('org.kde.plasma.timer',circle(12,14,8)+line('M10 2h4M12 2v4M18 8l2-2M12 14l3-4'))
 panel('user-none',circle(12,12,9.5)+small(person,.68,3.8,4.4))
 // Small outline portraits for the built-in profile choices.
 const portrait=(hair,face='')=>thin(line('M6 10v1a6 6 0 0 0 12 0v-1M4 22q1-4 8-4t8 4')+line(hair)+face,1.45)
 const glasses=circle(9,11,1.9)+circle(15,11,1.9)+line('M11 11h2')
 panel('user-mahatma-gandhi',portrait('M6 9a6 7 0 0 1 12 0M10 15l2-1 2 1',glasses))
 panel('user-grace-hopper',portrait('M5 9l-2-4 9-3 9 3-2 4H5M6 7h12',glasses))
 panel('user-ada-lovelace',portrait('M3 14Q0 3 12 3 24 3 21 14M5 10q5 0 7-5 2 5 7 5',circle(3.2,15,1.5)+circle(20.8,15,1.5)))
 panel('user-alice-in-wonderland',portrait('M3 17Q1 4 12 4 23 4 21 17M6 10l5-4 7 4M12 4l-3-3M12 4l4-3'))
 panel('user-leonardo-da-vinci',portrait('M3 16q0-9 2-10-2-4 7-4t7 4q2 1 2 10M5 6h14M7 14l5 8 5-8M9 14l3-2 3 2'))
 panel('user-mowgli',portrait('M4 16Q0 2 12 2t8 14M5 10l4-4v3l4-4 5 5M10 13q2 2 4 0'))
 panel('user-man',portrait('M5 10Q4 2 12 2h7l-1 8-3-4q-3 3-10 4'))
 map({
  'spectacle-symbolic':'applets-screenshooter','folder-templates-symbolic':'applets-template','user-available':'org.kde.ktpcontactlist',
  'system-upgrade':'org.kde.muonnotifier','camera-on':'webcam','phone-symbolic':'portable',
  'audio-headphones-symbolic':'headphone','audio-speakers-symbolic':'hifi','audio-card-symbolic':'internal'
 })
 panel('org.kde.plasma.digitalclock',rect(2,5,20,14,2.5)+line('M5 10l1-1v6M13 10l1-1v6M17 10l1-1v6')+dot(10,10.2)+dot(10,13.8))
 panel('org.kde.plasma.fuzzyclock',line('M13 3a9 9 0 1 1-7.9 13M12 7v5l3 2M2.5 6h5M2.5 11h5'))
 panel('org.kde.plasma.webbrowser',rect(2.5,3.5,19,17,2.5)+line('M3 9h18M8 4v5M10 16.5l4.5-4M11 12.5h3.5V16'))
 panel('org.kde.plasma.networkmanagement',circle(12,5.5,3)+circle(5.5,18.5,3)+circle(18.5,18.5,3)+line('M10.5 8.2l-3.6 7.5M13.5 8.2l3.6 7.5M8.5 18.5h7'))
 art('preferences-system-windows-effect-desktopgrid',repeat(4,i=>rect(2.5+10.7*(i%2),4+9.5*Math.floor(i/2),8.3,6.8,1.4)))
 art('preferences-system-windows-effect-presentwindows',rect(2.5,4,9,16,1.8)+rect(14.5,4,7,6,1.5)+rect(14.5,13,7,7,1.5))
 family('org.kde.plasma.',{
  'preferences-system-time':'analogclock','battery-full':'battery',
  'accessories-calculator-symbolic':'calculator','view-calendar':'calendar date','klipper':'clipboard',
  'color-picker':'colorpicker','devices':'devicenotifier','disk-quota':'diskquota systemmonitor.diskusage',
  'fifteenpuzzle':'fifteenpuzzle','folder-pictures-symbolic':'frame','org.kde.plasma.taskmanager':'icontasks',
  'start-here-kde':'kicker kickerdash kickoff kickofflegacy','mediacontrol':'mediacontroller',
  'preferences-desktop-icons':'quicklaunch',
  'preferences-devices-cpu':'systemmonitor.cpu','drive-harddisk-symbolic':'systemmonitor.diskactivity',
  'memory':'systemmonitor.memory','preferences-system-network-connection':'systemmonitor.net',
  'system-switch-user':'userswitcher','lock':'vault','audio-volume-high':'volume'
 })
 family('preferences-system-windows-effect-',{
  'preferences-system-tabbox':'coverswitch flipswitch','preferences-virtualization-container':'cubeslide',
  'preferences-system-windows':'dialog-parent highlightwindow',
  'brightness-low':'diminactive dimscreen','preferences-system-windows-effect-translucency':'fade fadedesktop',
  'preferences-desktop-animations':'glide magiclamp startupfeedback','preferences-system-windows-effect-contrast':'invert',
  'preferences-desktop-display':'kscreen','system-user-prompt':'login','system-log-out':'logout',
  'edit-find':'magnifier','window-maximize':'maximize','window-minimize':'minimize',
  'input-mouse-click-left':'mouseclick','preferences-desktop-gestures-screenedges':'screenedge',
  'spectacle-symbolic':'screenshot','preferences-system-performance':'showfps','preferences-desktop-color':'showpaint',
  'view-fullscreen':'resize scale-in','go-next':'slide slidingpopups','go-previous':'slideback',
  'view-split-left-right':'thumbnailaside','preferences-desktop-cursors':'trackmouse',
  'user-desktop-symbolic':'windowaperture','zoom-in':'zoom'
 })
 // Shared application and file-manager commands.
 art('application-exit',line('M10 3H4v18h6M10 12h12M17 7l5 5-5 5'))
 art('system-log-out-rtl',thin(line('M14 3.5h4q3 0 3 3v11q0 3-3 3h-4M15 12H3M8 7l-5 5 5 5'),2))
 art('list-remove-user',circle(9,8,4)+line('M2 20a7 6 0 0 1 14 0M16 10h6'))
 const members=circle(7.3,7,3.5)+circle(17.6,6.6,2.75)+line('M2 19.5V18q0-5 5.3-5t5.3 5v1.5ZM15 12.2q5-1.1 6.5 1.5')
 art('show-offline',circle(9.5,7.5,4)+line('M13 21H3v-1q0-6 6.5-6 3 0 4.5 1')+circle(18.5,18.5,3.3))
 art('meeting-attending-tentative',circle(9,7.5,4)+line('M15.5 21h-13v-1q0-6 6.5-6t6.5 6ZM16 6a2.8 2.8 0 1 1 4.2 2.4Q19 9 19 10.3')+dot(19,13.8))
 art('similarartists-amarok view-media-similarartists',circle(7.5,7.5,3.8)+line('M12 15q-1-2-4.5-2Q2 13 2 19v1h8M18 17V5l4-1')+circle(15.3,17.5,2.75))
 art('user-group-new resource-group-new',members+line('M15.6 19H22M18.8 15.8v6.4'))
 art('user-group-delete',members+line('M15.6 19H22'))
 const slider=line('M2.4 20.2h19.2')+dot(14.4,20.2,2.15)
 art('user-group-properties',circle(7.5,5.6,2.95)+circle(17,5.8,2.5)+line('M2 15q0-4 5.5-4t5.5 4ZM15.2 11Q22 10 22 15h-5.8')+slider)
 art('user-properties',circle(12,5.6,3.2)+line('M5.5 15q0-4 6.5-4t6.5 4Z')+slider)
 art('window-next',box+line('M7 12h10M13 8l4 4-4 4'))
 art('window-previous',box+line('M17 12H7M11 8l-4 4 4 4'))
 art('window-focus',box+circle(12,12,4)+dot(12,12))
 art('window-minimize-pip',box+rect(12,11,7,6,1)+line('M6 7l3 3M6 10h3V7'))
 art('window-restore-pip',box+rect(12,11,7,6,1)+line('M6 7l3 3M6 10V7h3'))
 art('tab-close-other',box+line('M9 4v16M13 10l5 5M13 15l5-5'))
 art('tab-detach',line('M12 5H3v15h16v-7M12 12l9-9M14 3h7v7'))
 art('bookmark-edit',line('M16 8V3H4v18l5-4M12 21l1-4 7-7 2 2-7 7Z'))
 art('folder-stash vcs-stash',rect(3,5,18,5,1.5)+line('M5 10v10h14V10M10 14h4'))
 art('office-chart-pie',line('M10 3a9 9 0 1 0 11 11H10ZM14 2a9 9 0 0 1 8 8h-8Z'))
 art('view-presentation',rect(3,4,18,13,1.5)+line('M12 17v4M8 21h8M6 13l4-4 3 3 4-5'))
 art('media-default-album',circle(12,12,9.5)+circle(12,12,2)+line('M5.5 12q.5-6 6.5-6.5M18.5 12q-.5 6-6.5 6.5'))
 map({
  'preferences-system-network':'globe','preferences-system-services':'services','insert-table':'table',
  'preferences-system-windows':'window-symbolic','preferences-desktop-virtual':'virtual-desktops',
  'preferences-desktop-search':'preferences-system-search-symbolic',
  'folder-new':'bookmark-add-folder','edit-copy':'tab-duplicate','edit-find-next':'go-down-search',
  'edit-find-previous':'go-up-search','go-first':'go-first-view go-first-view-page',
  'go-last':'go-last-view go-last-view-page','go-top':'go-up-skip','go-bottom':'go-down-skip',
  'go-previous':'go-previous-skip','go-next':'go-next-skip','preferences-system-users':'user-others',
  'fork':'vcs-branch','preferences-desktop-feedback':'help-feedback','preferences-desktop-keyboard':'help-keybord-shortcuts help-keyboard-shortcuts',
  'dialog-question':'help-whatsthis','emblem-favorite':'help-donate','media-playback-start':'media-track-show-active',
  'document-open':'document-open-data','scanner':'document-scan','document-edit':'edit-symbolic',
  'view-list-details':'view-catalog','preferences-desktop-display':'show-desktop-symbolic'
 })
}
