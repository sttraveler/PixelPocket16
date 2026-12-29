#include "Find.h"
#include "Art.h"
#include "Battery.h"
#include "../weather/Weather.h"
#include <BLEDevice.h>
#include <host/ble_store.h>
#include <BLEHIDDevice.h>
#include <esp_mac.h>
#include <atomic>

namespace phoneFind {
// Reset boot only. No advertising, HID profile or Wi-Fi task is running.
bool clearBonds(){
    if(!BLEDevice::init("PocketReset"))return false;
    bool ok=ble_store_clear()==0;
    BLEDevice::deinit(false);
    return ok;
}
namespace {
enum State { Idle, Waiting, Search, Linked, Ended, Error };
State state=Idle;
char name[20];
uint32_t started=0,lastPaint=0,lastSignal=0;
std::atomic<int> connection{-1};
std::atomic<bool> gone{false};
int signalDb=0;
BLEServer* server=nullptr;

bool initialized=false;
class Events final: public BLEServerCallbacks {
    void onConnect(BLEServer*,ble_gap_conn_desc* d) override {
        connection=d->conn_handle;
    }
    void onDisconnect(BLEServer*,ble_gap_conn_desc*) override {
        connection=-1;gone=true;
    }
};
Events events;
bool camera=false;
uint16_t reportHandle=0;
uint32_t releaseAt=0,flashAt=0;
int16_t clickSound[1600];
bool sendKey(uint8_t key){
    int id=connection.load();
    if(id<0 || !reportHandle)return false;
    auto buf=ble_hs_mbuf_from_flat(&key,1);
    return buf && !ble_gatts_notify_custom(id,reportHandle,buf);
}
uint8_t reportMap[]={
    0x05,0x0c,0x09,0x01,0xa1,0x01,0x85,0x01,
    0x15,0x00,0x25,0x01,0x09,0xcd,0x75,0x01,0x95,0x01,0x81,0x02,
    0x75,0x07,0x95,0x01,0x81,0x03,0xc0
};
// Static GATT definitions survive host restarts without per-search allocations.
struct Value {
    const void* data;
    uint16_t size;
};
static int accessValue(uint16_t,uint16_t,ble_gatt_access_ctxt* ctx,void* arg){
    auto v=static_cast<Value*>(arg);
    if(ctx->op==BLE_GATT_ACCESS_OP_WRITE_CHR)return 0;
    if(!v || os_mbuf_append(ctx->om,v->data,v->size))return BLE_ATT_ERR_INSUFFICIENT_RES;
    return 0;
}
bool installProfile(){
    static uint8_t info[]={0x11,1,0,2},neutral[]={0},reference[]={1,1};
    static uint8_t pnp[]={2,0,0,0,0,0,1},power=100;
    int level=M5.Power.getBatteryLevel();
    if(level>=0 && level<=100)power=level;
    static Value vals[]={{info,4},{reportMap,sizeof reportMap},{nullptr,0},{neutral,1},
                         {reference,2},{"PixelPocket",11},{pnp,7},{&power,1}};
    static const uint16_t ids[]={0x2a4a,0x2a4b,0x2a4c,0x2a4d,0x2908,0x2a29,0x2a50,0x2a19,0x1812,0x180a,0x180f};
    static ble_uuid16_t uuids[11]{};
    for(int k=0;k<11;k++){uuids[k].u.type=BLE_UUID_TYPE_16;uuids[k].value=ids[k];}
    static ble_gatt_dsc_def descriptors[2]{};
    descriptors[0].uuid=&uuids[4].u;
    descriptors[0].att_flags=BLE_ATT_F_READ;
    descriptors[0].access_cb=accessValue;descriptors[0].arg=&vals[4];
    static ble_gatt_chr_def hid[5]{},device[3]{},battery[2]{};
    auto add=[](ble_gatt_chr_def& chr,int k,int flags=BLE_GATT_CHR_F_READ){
        chr.uuid=&uuids[k].u;chr.access_cb=accessValue;
        chr.arg=&vals[k];chr.flags=flags;
    };
    add(hid[0],0);add(hid[1],1);add(hid[2],2,BLE_GATT_CHR_F_WRITE_NO_RSP);
    add(hid[3],3,BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_NOTIFY);
    hid[3].val_handle=&reportHandle;
    hid[3].descriptors=descriptors;
    add(device[0],5);add(device[1],6);
    add(battery[0],7,BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_NOTIFY);
    static ble_gatt_svc_def services[4]{};
    for(int k=0;k<3;k++){
        services[k].type=BLE_GATT_SVC_TYPE_PRIMARY;
        services[k].uuid=&uuids[k+8].u;
        services[k].characteristics=k==0?hid:k==1?device:battery;
    }
    return ble_gatts_count_cfg(services)==0 && ble_gatts_add_svcs(services)==0;
}
void stop(State next){
    if(initialized){
        if(releaseAt)sendKey(0);
        releaseAt=flashAt=0;
        BLEDevice::getAdvertising()->stop();
        int id=connection.load();
        if(id>=0){
            ble_gap_terminate(id,BLE_ERR_REM_USER_CONN_TERM);
            for(int n=0;n<50 && connection.load()>=0;n++)delay(10);
        }
        delay(25);

        BLEDevice::deinit(false);
        server=nullptr;initialized=false;
    }
    connection=-1;gone=false;
    state=next;signalDb=0;
    Serial.printf("FIND stop state=%d heap=%u\n",int(state),ESP.getFreeHeap());
}
bool begin(){
    if(ESP.getMaxAllocHeap()<16384 || ESP.getFreeHeap()<86016)return false;
    if(!BLEDevice::init(name))return false;
    initialized=true;
    reportMap[13]=camera?0xe9:0xcd;
    if(camera){
        uint8_t id[6];esp_read_mac(id,ESP_MAC_BT);
        uint8_t randomId[]={id[5],id[4],id[3],id[2],id[1],uint8_t(id[0]|0xc0)};
        if(ble_hs_id_set_rnd(randomId) || !BLEDevice::setOwnAddrType(BLE_OWN_ADDR_RANDOM))return false;
    }else if(!BLEDevice::setOwnAddrType(BLE_OWN_ADDR_PUBLIC))return false;
    BLESecurity security;
    security.setAuthenticationMode(true,false,true);
    security.setForceAuthentication(true);
    server=BLEDevice::createServer();
    if(!server)return false;
    server->setCallbacks(&events);
    server->advertiseOnDisconnect(false);
    if(!installProfile())return false;
    server->start();
    if(!server->isStarted())return false;
    auto adv=BLEDevice::getAdvertising();
    adv->setAppearance(0x03c0);
    adv->addServiceUUID(BLEUUID(uint16_t(0x1812)));
    adv->setScanResponse(true);
    adv->setName(name);
    return adv->start() && ble_gap_adv_active();
}
void paint(M5Canvas& c,uint32_t now){
    using namespace pocket;
    constexpr Color bg=0x071826,dim=0x93abc2;
    bool active=state==Search || state==Linked;
    Color light=state==Linked?0x57f1c2:active?0x60cfff:0x98adc0;
    c.fillScreen(bg);c.setTextWrap(false);c.setTextSize(1);c.setTextColor(0xffefcc);
    toolBar(c,camera?"CAM  A Shoot":active||state==Waiting?"FIND  A Stop":"FIND  A Go");
    Screen s{(uint16_t*)c.getBuffer()};
    auto label=[&](int y,const char* str,Color col,int size=1){
        c.setTextSize(size);c.setTextColor(col);
        c.drawString(str,(135-c.textWidth(str))/2,y);
    };
    label(34,name,dim);
    if(camera){
        bool ready=state==Linked;
        c.fillRoundRect(26,84,83,55,10,light);
        c.fillRoundRect(42,77,26,14,4,light);
        s.oval(67,111,25,25,bg);s.oval(67,111,21,21,0x326083);
        s.oval(67,111,16,16,0x132d49);s.oval(60,104,6,4,0xe0ffff,.88);
        s.oval(97,94,4,4,bg);
        label(170,ready?"READY":state==Error?"RETRY":"PAIR",light,2);
        label(209,ready?"A  Shutter":state==Error?"A  Retry":"Phone Bluetooth",dim);
        if(flashAt && now-flashAt<118)c.fillRect(0,20,135,220,0xffffffu);
        c.pushSprite(0,0);return;
    }
    float t=now*.0035f;
    for(int i=0;i<3;i++){
        float p=active?fmodf(i/3.f+now%2400/2400.f,1.f):i/3.f;
        int r=24+int(p*39);
        c.drawCircle(67,110,r,blend(bg,light,(1-p)*(active?.68f:.2f)));
    }
    if(active){
        for(int i=0;i<22;i++){
            float a=t-i*.052f;
            s.line(67,110,67+56*cosf(a),110+56*sinf(a),2,light,.32f-i*.014f);
        }
    }
    c.fillRoundRect(52,83,31,54,6,light);
    c.fillRoundRect(54,85,27,50,5,bg);
    s.block(63,88,9,2,light);s.block(63,130,9,2,light);
    if(state==Linked){
        int bars=signalDb?hi(1,lo(4,(signalDb+100)/12)):0;
        for(int i=0;i<4;i++)s.block(58+i*5,116-4*i,4,5+4*i,i<bars?light:0x244258);
    }else s.oval(67,110,4,4,light,active?.65f+.35f*sinf(3*t):.3f);
    static const char* captions[]={"STANDBY","STARTING","SEARCHING","CONNECTED","STOPPED","BLE ERROR"};
    label(172,captions[state],light,2);
    char detail[24];
    if(state==Linked && signalDb)snprintf(detail,sizeof detail,"%d dBm",signalDb);
    else if(active)snprintf(detail,sizeof detail,"%us left",(90000u-(now-started))/1000+1);
    else strcpy(detail,state==Waiting?"WAIT RADIO":"Bluetooth off");
    label(197,detail,dim);label(218,active||state==Waiting?"A Stop":"A Find phone",0xffefcc);
    c.pushSprite(0,0);
}
}
void open(bool photo){
    camera=photo;
    uint8_t id[6]{};
    esp_read_mac(id,ESP_MAC_WIFI_STA);
    snprintf(name,sizeof name,camera?"PocketCam %02X%02X":"PocketFind %02X%02X",id[4],id[5]);
    if(camera){
        started=millis();
        for(int i=0;i<1600;i++){
            int n=i<890?i:i-890;
            clickSound[i]=(int(pocket::noise(i)&32767)-16384)*expf(-n/110.f);
        }
    }
    state=camera?Waiting:Idle;lastPaint=millis()-100;
}
void close(){stop(Idle);if(camera)M5.Speaker.end();camera=false;}
void button(){
    if(!M5.BtnA.wasClicked())return;
    if(camera){
        if(state==Error){state=Waiting;started=millis();}
        else if(state==Linked && !releaseAt && millis()-flashAt>300 && sendKey(1)){
            flashAt=millis();releaseAt=flashAt+45;
            if(M5.Speaker.begin())M5.Speaker.playRaw(clickSound,1600,16000);
        }
        lastPaint=millis()-100;return;
    }
    if(state==Search || state==Linked || state==Waiting)stop(Idle);
    else {state=Waiting;started=millis();}
    lastPaint=millis()-100;
}
void tick(M5Canvas& c){
    uint32_t now=millis();
    if(state==Waiting){
        if(now-started>15000)stop(Error);
        else if(weatherApp::radioIdle()){
            if(begin()){
                state=Search;started=millis();
                Serial.printf("FIND advertising %s heap=%u\n",name,ESP.getFreeHeap());
            }else stop(Error);
            now=millis();
        }
    }
    if(state==Search || state==Linked){
        int id=connection.load();
        if(releaseAt && int32_t(now-releaseAt)>=0){
            if(sendKey(0) || now-flashAt>350)releaseAt=0;
        }
        if(camera && gone){stop(Waiting);started=millis();}
        else if(gone || (!camera && now-started>=90000))stop(Ended);
        else if(id>=0 && now-lastSignal>=450){
            lastSignal=now;
            ble_gap_conn_desc d{};
            if(!ble_gap_conn_find(id,&d) && d.sec_state.encrypted && d.sec_state.bonded){
                state=Linked;
                int8_t value=0;
                if(!ble_gap_conn_rssi(id,&value) && value<0)
                    signalDb=signalDb?(signalDb*3+value)/4:value;
                Serial.printf("FIND connected RSSI=%d\n",signalDb);
            }
        }
    }
    if(now-lastPaint>=80 && c.getBuffer()){lastPaint=now;paint(c,now);}
    delay(4);
}
}
