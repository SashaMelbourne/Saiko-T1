"""Silent MPRIS source, intended only for a private test bus."""
from pathlib import Path
import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

ROOT = 'org.mpris.MediaPlayer2'
PLAYER = ROOT + '.Player'
PROPS = 'org.freedesktop.DBus.Properties'
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
name = dbus.service.BusName(ROOT+'.SaikoT1Test',bus)
class Player(dbus.service.Object):
    def __init__(self):
        super().__init__(name,'/org/mpris/MediaPlayer2')
        self.p = {'PlaybackStatus':'Playing', 'CanPlay':True,'CanPause':True,'CanGoNext':True,
                  'CanGoPrevious':True,'CanSeek':True,'CanControl':True,
                  'Position':dbus.Int64(82000000), 'Rate':1.0, 'Volume':0.0,
                  'Metadata':dbus.Dictionary({
                    'mpris:trackid':dbus.ObjectPath('/test/1'), 'mpris:length':dbus.Int64(221000000),
                    'xesam:title':'Отражение','xesam:artist':dbus.Array(['Saiko T1'],signature='s'),
                    'mpris:artUrl':(Path(__file__).resolve().parents[2]/'Saiko-T1-Dark/128x128/apps/firefox.png').as_uri()
                  },signature='sv')}
    @dbus.service.method(PROPS,in_signature='s',out_signature='a{sv}')
    def GetAll(self,iface):
        return self.p if iface==PLAYER else {'Identity':'Тестовый плеер','CanRaise':False,'CanQuit':False,'HasTrackList':False}
    @dbus.service.method(PROPS,in_signature='ss',out_signature='v')
    def Get(self,iface,key):
        return self.GetAll(iface)[key]
    @dbus.service.signal(PROPS,signature='sa{sv}as')
    def PropertiesChanged(self,iface,changes,invalidated):
        pass
    @dbus.service.method(PLAYER)
    def PlayPause(self):
        self.p['PlaybackStatus']='Paused' if self.p['PlaybackStatus']=='Playing' else 'Playing'
        self.PropertiesChanged(PLAYER,{'PlaybackStatus':self.p['PlaybackStatus']},[])
        print(self.p['PlaybackStatus'],flush=True)
player = Player()
GLib.MainLoop().run()
