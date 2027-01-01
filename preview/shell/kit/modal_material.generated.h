// Generated from the canonical modal candidate role and exact V6 fragment.
#pragma once
namespace SaikoModalMaterial {
constexpr auto digest="settings-modal/v3:1e843386b176bac6d1f6fe65e8c9ff584be6d870c1e7e2a9a845346bacf70284";
constexpr auto api="org.saiko.T1.SettingsModalMaterial3",path="/SaikoT1/SettingsModalMaterial",service="org.saiko.T1.SettingsModal",preference="settingsModalRegular";
constexpr bool defaultEnabled=false;
constexpr int outside=24,group=16,gap=8,height=34,padding=12,iconGap=6;
constexpr float limit(bool light){return light?0.384992889f:0.118527951f;}
template<class Rect> bool validGroup(const Rect &box,const Rect &a,const Rect &d,const Rect &c){
    for(const auto &q:{a,d,c})
        if(!box.contains(q)||q.height()!=height||q.width()<60||q.width()>300||q.y()!=box.height()-outside-height)return false;
    return a.x()>=outside&&a.y()>=box.height()/2&&a.x()+a.width()+gap==d.x()
        &&d.x()+d.width()+gap==c.x()&&c.x()+c.width()+outside==box.width();
}
constexpr int expiryMs=1800,sweepMs=250,minimumIntervalMs=120,ownerMax=1,globalMax=4,ownerRequestsPerSecond=30,trackedOwnersMax=16;
constexpr int focusInset=2,focusWidth=2;
constexpr int renewMs=620;
constexpr int mode(bool light){return light?2:1;}
constexpr auto normal(bool light){return light?"#202020":"#f3f3f3";}
constexpr auto onTint(bool light){return normal(light);}
// Actual native peer plate state comes from the same existing DS secondary action role.
constexpr auto secondaryPaint(bool light){return light?"#000000":"#ffffff";}
constexpr auto disabledPaint(bool light){return light?"#000000":"#ffffff";}
constexpr double secondaryAlpha(bool light,int state){
    constexpr double l[3]={0.11,0.145,0.21};
    constexpr double d[3]={0.135,0.175,0.21};
    return light?l[state]:d[state];
}
constexpr double disabledAlpha(bool light){return light?0.05:0.055;}
constexpr double disabledInkAlpha(bool light){return light?0.56:0.56;}

constexpr bool darkTintInk(int regularMode){return regularMode==2;}
constexpr bool eligible(bool light,double y){return light?y<=0.081:y>=0.35;}
}
