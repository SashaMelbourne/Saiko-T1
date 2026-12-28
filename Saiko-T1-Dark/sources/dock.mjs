// Silhouette adapted from KDE's org.kde.dolphin.svg, path1, outer subpath.
// SPDX-FileCopyrightText: 2016 Alessandro Longo <alessandro.longo@kdemail.net>
// SPDX-FileCopyrightText: 2025 Darshan Phaldesai <dev.darshanphaldesai@gmail.com>
// SPDX-License-Identifier: LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
// Single closed folder with no insert. The mark meets the bottom edge.
const folder='M6 30 Q6 14 22 14 H43 Q50 14 55 19 L60 24 Q64 28 70 28 H105 Q122 28 122 45 V97 Q122 114 105 114 H23 Q6 114 6 97Z'
const dolphin='m 37.90269,32.62109 c -2.81948,0.0187 -6.31091,0.81893 -10.55664,3.12305 C 17.64151,41.01071 15.00615,50.36187 7.92222,57.9668 L 41.098,57.9863 c 0.40751,-7.78679 4.20506,-10.1008 10.11719,-16.90235 0,0 3.74379,-3.30786 2.9082,-6.42187 -0.88465,-3.29683 -7.73537,0.70531 -8.5,0.21484 -1.58132,-1.01431 -4.09566,-2.27984 -7.7207,-2.25586 z'
const face=(light)=>[
 {svg:'<path d="'+folder+'"/>',a:light?'eaeaea':'606060',c:light?'d2d2d2':'2d2d2d',
  b:4.15,z:2,power:light?.45:.82,shadow:light?.17:.25},
 {svg:'<path transform="translate(9.8 12.5) scale(1.75)" d="'+dolphin+'"/>',
  a:light?'27998f':'85eadc',c:light?'005952':'38b7aa',b:1.55,z:.76,power:.57,shadow:light?.11:.22}
]
// Same neutral ceramic and matte glass as the Light devices.
const terminal=[
 {svg:'<rect x="7" y="7" width="114" height="114" rx="24"/>',a:'f6f6f6',c:'c8c8c8',b:4,z:2,power:.54,shadow:.17},
 {svg:'<rect x="17" y="17" width="94" height="94" rx="16"/>',a:'484848',c:'212121',b:-3.2,z:0,power:.74,shadow:0},
 {svg:'<path d="M50 41L73 64L50 87" stroke="black" stroke-width="8" fill="none" stroke-linecap="round" stroke-linejoin="round"/>',a:'ffffff',c:'e5e5e5',b:1.55,z:1.45,power:.55,shadow:.27}
]
// The six strands follow the 1024-unit ChatGPT application mark. Cast them
// together so the crossings share a single matte surface and a soft shadow.
const strand = 'M419 565.7V347.5L556 268.4A145.8 145.8 0 0 1 768.5 441.5'
const knot = Array.from({length:6}, (_, i) =>
    `<path transform="rotate(${i*60} 512 512)" d="${strand}"/>`).join('')
const saikot1 = {a:'f7f7f7',c:'dedede',b:4.7,z:2,power:.34,shadow:.17}
const graphite = {a:'535353',c:'353535',b:1.55,z:1.5,power:.26,shadow:.23}
const chatgpt = [
 {svg:'<path d="M43 7H85C108 7 120 19 120 42V85C120 108 108 120 85 120H43C20 120 8 108 8 85V42C8 19 20 7 43 7Z"/>',...saikot1},
 {svg:`<g transform="translate(-3 -3.5) scale(.13086)" fill="none" stroke="black" stroke-width="38" stroke-linecap="round" stroke-linejoin="round">${knot}</g>`,
  ...graphite}
]
// Letter shapes follow the 256 px Epic Games Launcher mark. The shield is a
// single piece of ceramic with no frame. Keep the two counters open.
const epicType = [
 'M55 40H86.5V52.5H69.5V77.7H85.8V90.2H69.5V117.5H87V130H55Z',
 'M93.5 130V40H115Q132.5 40 132.5 57V80Q132.5 97.5 115 97.5H107.5V130Z M107.5 52V85.2H113Q118.5 85.2 118.5 80V57.2Q118.5 52 113 52Z',
 'M138.7 40H152.8V130H138.7Z',
 'M201 74H187V56Q187 51 182 51H179Q174 51 174 56V113.5Q174 118.5 179 118.5H182Q187 118.5 187 113.5V93H201V114Q201 131 184.5 131H176.5Q160 131 160 114V55.5Q160 39 176.5 39H184.5Q201 39 201 55.5Z',
 'M81 155L76.5 160.5Q73.5 158 69.5 158C60 158 60 173.5 70 173.5Q73 173.5 75 172V168.7H69.5V163.2H82V175.5Q77 180 69.5 180C49.5 180 50 151 69.5 151Q76.5 151 81 155Z',
 'M84 179.3L96 151.7H103.5L115.4 179.3H107.2L105.2 174.4H94L92 179.3Z M96.5 168.5H102.8L99.6 160.5Z',
 'M118 179.3V151.7H126L132.8 162.5L139.6 151.7H147.5V179.3H140V163.5L132.8 174.3L125.4 163.5V179.3Z',
 'M152.7 151.7H175V158.1H160.3V162.3H173.6V168.3H160.3V172.8H175.2V179.3H152.7Z',
 'M200.5 155L196.5 160.5Q192.5 157.5 188.5 157.5C185 157.5 185 160.4 188 161.1L193 162.4C206 165.5 203.8 180 189.8 180Q182.6 180 177.3 175.5L181.6 170.4Q186 173.8 190.2 173.8C194.6 173.8 194.5 170.9 191.8 170L186.1 168.5C173.2 165.3 175.8 151 189 151Q196 151 200.5 155Z',
 'M95 208.5H161Q162 208.5 161 209.5L128 223.5L95 209.5Q94 208.5 95 208.5Z'
]
const epic = [
 {svg:'<path d="M21 5H107Q116.5 5 116.5 14.5V96Q116.5 102.5 110.5 105L68 122Q64 124 60 122L17.5 105Q11.5 102.5 11.5 96V14.5Q11.5 5 21 5Z"/>',...saikot1},
 {svg:`<path transform="scale(.5)" fill-rule="evenodd" d="${epicType.join(' ')}"/>`,...graphite,b:1,z:1.05,shadow:.18}
]
console.log(JSON.stringify({'dolphin-dark':face(false),'dolphin-light':face(true),'konsole-light':terminal,'chatgpt-light':chatgpt,'epic-light':epic}))
