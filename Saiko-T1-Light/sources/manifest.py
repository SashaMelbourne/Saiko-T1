"""Reconcile desktop entry icon names, logo aliases and the original Prism inventory."""
from pathlib import Path
import json
import sys
import shutil
import configparser

root = Path(__file__).resolve().parents[1]
sections={'apps':'Applications', 'places':'Places', 'categories':'Categories', 'devices':'Devices','mimetypes':'MimeTypes'}
sizes=[16,22,24,32,40,48,64,96,128,256,512]
outdir=Path.cwd()
theme=outdir/'Saiko-T1-Dark'
def catalog(drawings):
    old=json.loads((root/'design/catalog.json').read_text())
    built={p.stem for p in (root/'masters-dark').glob('*.png')}
    app={p.stem for p in (root/'app-masters').glob('*.png')}
    models=set(drawings)
    assert not app.intersection(models)
    names=built|app|models
    linux=json.loads((root/'design/linux.json').read_text())
    assert names.isdisjoint(linux)
    extra_devices={'media-flash','printer','network-wired','battery','drive-harddisk-encrypted','drive-harddisk-solidstate'}
    extra_apps={'qv4l2','qvidcap','winetricks','assistant'}
    order=list(old)
    order[order.index('org.cachyos.hello')]='cachyos'
    old['cachyos']=old.pop('org.cachyos.hello')
    old['cachyos']['aliases'].append('org.cachyos.hello')
    missing=set(old)-names
    if missing: raise RuntimeError(f'Missing masters: {sorted(missing)}')
    order+=sorted(names-set(order))
    out={}
    for n in order:
        if n in old: group=old[n]['section']
        elif n in extra_apps: group='apps'
        elif n in extra_devices: group='devices'
        elif n.startswith('folder-'): group='places'
        elif n.startswith('applications-'): group='categories'
        else: group='mimetypes'
        out[n]={'section':group,'aliases':[],
                'source':'dock' if n in built else 'app' if n in app else 'model'}
    for n,entry in linux.items():
        src=root/'design/artwork'/entry['artwork']
        assert src.is_file() and (src.suffix=='.svg' or (n.startswith('steam_icon_') and src.suffix=='.png')) and '/' not in n, n
        out[n]=dict(section='apps',source='linux',title=entry['title'],
                    family=entry['family'],artwork=entry['artwork'],aliases=[])
        if entry.get('dockSizes'):
            out[n]['dockSizes']=True
    menus=json.loads((root/'saikot1/launchers.json').read_text())
    for key,entry in menus.items():
        if key!='cachyos':
            assert key not in out
            out[key]=dict(section='apps',source='launcher',title=entry['title'],
                          family='Кнопка меню',aliases=[])
    owners={n:n for n in out}
    # A preference or command is not the launcher/category it controls.
    # Shared icon names are dispatched by size in compact.py.
    actions={'go-home','document-open-recent','bookmarks-organize',
             'preferences-desktop','preferences-other','preferences-desktop-user',
             'preferences-desktop-gaming','bookmarks','folder-open-recent','home','trash-empty'}
    def add(n,aliases):
        if n not in out: raise ValueError(n)
        for a in aliases:
            if a in owners or a in actions: continue
            if '/' in a or not a: raise ValueError(a)
            out[n]['aliases'].append(a)
            owners[a]=n
    # Dedicated artwork takes priority over legacy generic fallbacks.
    for key,entry in menus.items():
        add(key,entry['aliases'])
        assert out[key]['aliases']==entry['aliases']
    for n,e in linux.items():
        add(n,e['aliases'])
        assert out[n]['aliases']==e['aliases'],n
    add('folder-yellow',['yellow-folder'])
    # These names predate dedicated drawings. Claim them before importing the
    # generic aliases in the earlier catalogue.
    for target,keys in {
        'drive-harddisk-solidstate':'drive-harddisk-ssd',
        'folder-locked':'inode-directory-locked',
        'application-x-python':'text-x-python text-x-python2 text-x-python3',
        'application-x-shellscript':'text-x-shellscript',
        'application-x-windows-executable':'application-x-msdownload application-vnd.microsoft.portable-executable application-x-ms-ne-executable application-x-ms-dos-executable application-x-dosexec',
        'application-x-appimage':'application-vnd.appimage application-x-iso9660-appimage',
        'application-x-cd-image':'application-vnd.efi.iso',
        'text-x-patch':'text-x-diff',
        'text-x-script':'text-rust',
        'image-x-generic':'application-x-krita',
    }.items():add(target,keys.split())
    for n,e in old.items():add(n,e['aliases'])
    extra={
       'org.telegram.desktop':'TelegramDesktop org.telegram.desktop.webview',
       'steam':'steam_icon_0 steam-client Steam',
       'org.kde.dolphin':'org.kde.dolphin.desktop',
       'cachyos-pi':'org.cachyos.cachyos-pi',
       'fortnite':'FortniteClient-Win64-Shipping.exe fortnitelauncher.exe',
       'utilities-system-monitor':'org.kde.plasma.systemmonitor plasma_systemmonitor',
       'kdeconnect':'org.kde.kdeconnect kdeconnect-app kdeconnect-sms',
       'preferences-system':'systemsettings6 org.kde.systemsettings5',
       'applications-settings':'preferences-desktop applications-configuration',
       'applications-favorites':'bookmarks-organize',
       'kmenuedit':'org.kde.kmenuedit.desktop',
       'wine':'org.winehq.wine winecfg',
       'assistant':'assistant-qt6 assistant-qt5',
       'folder':'folder-new-template folder_color_default',
       'folder-pictures':'folder-photography folder-camera folder-picture folder-photo folder_images folder_pictures folder_color_default_pictures',
       'folder-favorites':'folder-favorite folder-starred folder-bookmarks',
       'folder-downloads':'folder-downloads-open folder_download folder_downloads folders-downloads folder_color_default_downloads',
       'folder-network':'folder-web folder-samba folder-remote-smb folder-remote-ftp folder-remote-ssh network-folder folder-nfs folder-remote-nfs',
       'folder-cloud':'folder-owncloud folder-gdrive folder-onedrive folder-mega',
       'folder-git':'folder-github folder-gitlab folder-repository folder-project folder-src',
       'folder-publicshare':'folder-share folder-users-public folder-shared-public folders-publicshare folder_color_default_public',
       'folder-unlocked':'folder-decrypted',
       'folder-desktop':'folder_color_default_desktop',
       'folder-html':'folder_html',
       'folder-documents':'folder-txt folders-documents folder_color_default_documents',
       'folder-music':'folders-music folder_color_default_music',
       'folder-templates':'folder_color_default_templates',
       'folder-videos':'folder-videocamera folders-videos folder_color_default_videos',
       'folder-home':'folder_home',
       'folder-open':'folder_open folder-visiting folder-drag-accept',
       'folder-locked':'folder-password folder-important-private',
       'folder-violet':'folder-purple purple-folder',
       'folder-grey':'folder-gray gray-folder',
       'user-trash-full':'user-trash-full-open trash-can-full',
       'user-home':'home folder-home-open',
       'user-desktop':'desktop-environment',
       'drive-harddisk-solidstate':'drive-harddisk-nvme drive-harddisk-sdd drive-ssd',
       'media-flash':'media-flash-sd media-flash-sdhc media-flash-memory-stick media-flash-mmc drive-removable-media-flash',
       'drive-optical':'media-optical-blu-ray media-optical-audio media-optical-video media-optical-data',
       'drive-removable-media':'drive-removable-media-usb-harddisk media-removable drive-harddisk-usb3',
       'printer':'printer-network printer-laser printer-remote',
       'camera-photo':'camera-video',
       'audio-headphones':'audio-headphones-bluetooth',
       'audio-headset':'audio-headset-bluetooth',
       'application-x-font-ttf':'font-x-generic font-ttf font-otf font-woff font-woff2 application-x-font-otf application-font-woff application-x-font',
       'application-x-cd-image':'application-x-iso9660-image application-x-raw-disk-image application-iso-image',
       'application-x-compressed-tar':'application-zstd application-x-compressed application-x-bzip application-x-tar+gzip application-vnd.debian.binary-package application-x-rpm application-x-7zip-compressed application-x-zstd application-x-compressed-zip application-x-tarz application-x-lzma-compressed-tar',
       'application-x-sqlite3':'application-sqlite3 application-x-sqlite2 application-vnd.sqlite3',
       'application-x-yaml':'text-yaml application-yaml text-x-yaml',
       'application-x-python':'text-python',
       'application-pgp-encrypted':'application-pgp-signature application-pgp-keys application-pkcs12',
       'text-markdown':'text-x-markdown',
       'text-x-ini':'text-x-properties text-x-toml application-toml',
       'text-x-script':'text-x-go text-x-csharp text-x-rust text-x-kotlin text-x-haskell text-x-lua text-x-ruby text-x-php application-x-php text-x-sql application-sql',
       'image-x-generic':'image-jpg image-heic image-x-adobe-dng image-jxl image-x-icon image-vnd.microsoft.icon image-x-xcf image-x-eps image-x-tga image-x-psd image-vnd.adobe.photoshop image-ico image-svg+xml-compressed image-x-krita',
       'video-x-generic':'video-mpeg2 video-ogg video-avi video-3gpp video-x-flv video-x-ms-wmv video-x-m4v',
       'audio-x-generic':'audio-aac audio-x-opus+ogg audio-opus audio-wavpack audio-x-aiff audio-midi audio-x-m4a audio-x-ape audio-mp3 audio-x-ms-wma audio-x-vorbis',
       'application-epub+zip':'application-x-fictionbook+xml application-x-mobipocket-ebook',
       'model-x-generic':'model-obj model-stl model-gltf+json model-gltf-binary application-x-blender',
       'x-office-spreadsheet':'application-vnd.ms-excel.sheet.macroEnabled.12',
       'application-x-windows-executable':'application-x-msi application-msi application-x-msdos-program',
    }
    for n,v in extra.items():add(n,v.split())
    add('spectacle',['accessories-screenshot-tool','ksnapshot','org.xfce.screenshooter'])
    add('okular',['graphics-viewer-document'])
    add('kwalletmanager',['kwalletmanager2','org.kde.kwalletmanager5'])
    add('plasmadiscover',['muondiscover'])
    for n,v in json.loads((root/'design/kde-mimes.json').read_text()).items():add(n,v)
    for n in names:
        if n.startswith('folder-') and n[7:] in {'brown','turquoise','magenta','black','cyan','pink','yellow'}:add(n,[n[7:]+'-folder'])
    assert not (set(k for n,v in old.items() for k in [n]+v['aliases'])-set(owners)-actions)
    return out

def write_index():
    cf=configparser.ConfigParser(interpolation=None)
    cf.optionxform=str
    with (theme/'index.theme').open() as f:cf.read_file(f)
    h=cf['Icon Theme']
    h['Comment']='Matte application icons and symbolic controls for Plasma'
    h['Comment[ru]']='Матовые объёмные значки и контурные элементы интерфейса Plasma'
    h['Inherits']='breeze-dark,breeze,Tela-circle-dark,hicolor'
    for k,c in [('actions','Actions'),('panel','Status'),('status','Status'),('devices','Devices'),('places','Places')]:
        cf['symbolic/'+k]={'Size':'22','MinSize':'8','MaxSize':'512','Type':'Scalable','Context':c}
    for g,context in sections.items():
        for s in sizes:
            k=f'{s}x{s}/{g}'
            if k not in cf:
                cf[k]={'Size':str(s),'Type':'Fixed','Context':context}
    h['Directories']=','.join(k for k in cf.sections() if k!='Icon Theme')
    with (theme/'index.theme').open('w') as f:cf.write(f,space_around_delimiters=False)

if __name__=='__main__':
    if sys.argv[1]=='--menus':
        for key,entry in json.loads((root/'saikot1/launchers.json').read_text()).items():
            for logo in theme.glob('*x*/apps/'+key+'.png'):
                dest=outdir/'Saiko-T1'/logo.relative_to(theme)
                shutil.copyfile(logo,dest)
                for alias in entry['aliases']:
                    dest.with_name(alias+'.png').symlink_to(dest.name)
        sys.exit(0)
    data=catalog(json.loads(Path(sys.argv[1]).read_text()))
    (outdir/'catalog-dark.json').write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n')
    print({k:sum(v['section']==k for v in data.values()) for k in sections}, len(data),'drawings,',sum(1+len(v['aliases']) for v in data.values()),'names')
    write_index()
