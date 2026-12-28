// Standalone menu silhouettes. The same paths feed the Saiko T1 renderer
// and 24px symbolic requests. The transparent areas show the panel itself.
import {readFileSync,existsSync} from 'node:fs'
import {fileURLToPath} from 'node:url'
const local = new URL('./launchers.json',import.meta.url)
export const menus=JSON.parse(readFileSync(existsSync(local)?local:new URL('../saikot1/launchers.json',import.meta.url)))
// KDE Breeze start-here-kde.svg: keep the asymmetric dot positions.
// Arch and Fedora follow the local archlinux-logo and Fedora Infinity marks.
// The Debian brush tapers are simplified for the panel's smallest sizes.
const shapes={
 'start-here-kde':[
  'M77 9Q79 7 81 9L114 42Q117 45 114 48L81 81Q79 83 77 81L67 71Q65 69 67 67L89 45L67 23Q65 21 67 19Z',
  'M46 18a7.5 7.5 0 1 1-15 0a7.5 7.5 0 1 1 15 0Z',
  'M32 61a10.5 10.5 0 1 1-21 0a10.5 10.5 0 1 1 21 0Z',
  'M66 105a14 14 0 1 1-28 0a14 14 0 1 1 28 0Z'
 ],
 archlinux:[
  'M64 6C59 19 55 29 49 40Q54 46 64 53Q53 49 47 44C39 60 26 85 6 120Q32 105 52 101C47 73 80 70 76 101Q95 105 122 120L111 100Q105 94 91 87Q102 90 107 93C85 52 78 39 64 6Z'
 ],
 fedora:[
  'M64 11A53 53 0 0 1 64 117H20Q11 117 11 108V64A53 53 0 0 1 64 11Z M81 23C67 23 57 33 57 47V57H47A7 7 0 0 0 47 71H57V81C57 89 51 93 42 91C33 89 30 102 39 105C56 110 71 98 71 81V71H81A7 7 0 0 0 81 57H71V47C71 39 77 35 86 37C95 39 98 26 89 23.8Q85 23 81 23Z'
 ],
 debian:[
  'M77 120C49 118 26 98 21 72L18 76C11 40 33 10 66 8Q79 7 90 13L88 10C107 18 115 34 113 51L110 48C111 67 96 84 78 84C61 84 50 73 50 59C50 46 59 37 71 37Q83 37 88 47Q80 41 72 43C56 46 55 66 69 72Q82 78 95 64L92 65C105 46 91 23 69 24C45 24 30 45 33 70L35 67C37 93 52 111 77 120Z'
 ]
}
export const symbols=Object.fromEntries(Object.entries(shapes).map(([id,paths])=>[id,paths.join(' ')]))
if(process.argv[1]===fileURLToPath(import.meta.url)){
 const art={}
 for(const [id,paths] of Object.entries(shapes)){
  art[id]=paths.map(d=>({svg:'<path fill-rule="evenodd" d="'+d+'"/>',
    a:'88e1d5',c:'26a89b',b:3.1,z:1.55,power:.57,shadow:.22}))
 }
 console.log(JSON.stringify(art))
}
