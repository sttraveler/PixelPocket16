#include <M5Unified.h>
#include <esp_log.h>
#ifdef ARDUINO_ARCH_ESP32
#include <new>
#endif
#include <Preferences.h>
#include <esp_random.h>
#include "pocket/Remote.h"
#include "weather/Weather.h"
#include <math.h>
#include "pocket/Games.h"
#include "pocket/Balloon.h"
#include "pocket/Battery.h"
#include "pocket/Firefly.h"
#include "pocket/Find.h"
#include "pocket/ActionKey.h"
#include "pocket/Art.h"
namespace {
constexpr float IMU_LPF_ALPHA=.52f;
constexpr int SYSTEM_BRIGHTNESS=80;
struct {float gravityX,gravityY,gravityZ;bool imuReady;} gravity;
static M5Canvas                            gCanvas(&M5.Display);
// Keep the two largest scene buffers out of the internal RAM needed by Wi-Fi.
// These objects live for the full lifetime of the sketch.
struct ToolBuffers {
    pocket::Bottle bottle;
    pocket::Dice dice;
    pocket::Glass glass;
    pocket::Balloon balloon;
};
static ToolBuffers* effects = nullptr;
// Gyro availability is independent of the gravity filter being primed.
static bool gImuReady=false;
static uint32_t gLastLoopUs  = 0;
static float    gAccX            = 0.0f;
static float    gAccY            = 0.0f;
static float    gAccZ            = 0.0f;
static bool     gAccInitialized  = false;
static uint32_t gImuPollAccumMs  = 0u;
static float    gLastLinG        = 0.0f;
static uint32_t gShakeCooldownMs = 0u;
static bool     gPendingShake    = false;

static inline float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static void syncScreenGravityFromImu() {
    if (!gImuReady || !gAccInitialized) {
        gravity.gravityX = 0.0f;
        gravity.gravityY = 1.0f;
        gravity.gravityZ = 0.0f;
        gravity.imuReady = false;
        return;
    }

    // M5Unified 0.3.1 already maps the StickS3 BMI270 to (rawY, -rawX).
    // Convert support acceleration to screen gravity (+X right, +Y down).
    float gx = -gAccX;
    float gy =  gAccY;
    switch (M5.Display.getRotation() & 3u) {
        case 1u: gx =  gAccY; gy =  gAccX; break; // landscape
        case 2u: gx =  gAccX; gy = -gAccY; break;
        case 3u: gx = -gAccY; gy = -gAccX; break;
        default: break; // portrait match
    }

    gravity.gravityX = clampf(gx, -1.0f, 1.0f);
    gravity.gravityY = clampf(gy, -1.0f, 1.0f);
    gravity.gravityZ = clampf(gAccZ, -1.0f, 1.0f);
    gravity.imuReady = true;
}

enum Tool : uint8_t { SKY=0, BOTTLE, GLASS, DICE, REMOTE=4, BALLOON=6, PHOTO, FIND_PHONE, TUNER };
static Tool tool=SKY;
// Persistent IDs: 4 stays remote, 5 belongs to the legacy wand.
static Tool nextTool(Tool t){
    switch(t){
        case SKY:return BOTTLE;
        case BOTTLE:return GLASS;
        case GLASS:return DICE;
        case DICE:return BALLOON;
        case BALLOON:return TUNER;
        case TUNER:return REMOTE;
        case REMOTE:return PHOTO;
        case PHOTO:return FIND_PHONE;
        default:return SKY;
    }
}
enum Page : uint8_t { TOOLS, GAMES };
static Page page=TOOLS;
static uint8_t gameTab=0;
static bool bluetooth(){return page==TOOLS && (tool==PHOTO || tool==FIND_PHONE);}
static bool toolsPage=false;
static void updateImuGravity(uint32_t dtMs){
    if(!gImuReady || !dtMs)return;
    gShakeCooldownMs=gShakeCooldownMs>dtMs?gShakeCooldownMs-dtMs:0;
    bool fish=page==GAMES && gameTab==2;
    gImuPollAccumMs+=dtMs;
    if(gImuPollAccumMs<(fish?10u:20u))return;
    gImuPollAccumMs=0;
    float ax,ay,az;
    if(fish){
        auto mask=M5.Imu.update();
        auto& m=M5.Imu.getImuData();
        if(mask&m5::IMU_Class::sensor_mask_gyro)
            arcade::lakeSample(m.accel.x,m.accel.z,m.gyro.x,m.gyro.z,millis());
        if(!(mask&m5::IMU_Class::sensor_mask_accel))return;
        ax=m.accel.x;ay=m.accel.y;az=m.accel.z;
    }else if(!M5.Imu.getAccelData(&ax,&ay,&az))return;
    if(toolsPage && tool==BALLOON)effects->balloon.sample(millis(),ax,ay,az);
    if (!gAccInitialized) {
        gAccX = ax;
        gAccY = ay;
        gAccZ = az;
        gAccInitialized = true;
        gLastLinG       = 0.0f;
    } else {
        // 高通线性加速度分量用于检测甩动动作（必须在更新 gAcc 前计算）
        const float dx = ax - gAccX;
        const float dy = ay - gAccY;
        const float dz = az - gAccZ;
        gLastLinG = sqrtf(dx * dx + dy * dy + dz * dz);
        if (gLastLinG > 1.02f && gShakeCooldownMs == 0u) {
            gPendingShake    = true;
            gShakeCooldownMs = 550u;
        }

        gAccX = gAccX * IMU_LPF_ALPHA + ax * (1.0f - IMU_LPF_ALPHA);
        gAccY = gAccY * IMU_LPF_ALPHA + ay * (1.0f - IMU_LPF_ALPHA);
        gAccZ = gAccZ * IMU_LPF_ALPHA + az * (1.0f - IMU_LPF_ALPHA);
    }

    syncScreenGravityFromImu();
}

static Preferences pages;
static bool tapped=false;
static uint32_t toolFrame=0,toolImu=0,meterLastGood=0;
static void openTool(){
    gPendingShake=false;
    tapped=false;
    toolFrame=toolImu=millis();
    if(tool==SKY){
        gCanvas.deleteSprite();
        weatherApp::open();
        return;
    }
    if(!gCanvas.getBuffer()){
        gCanvas.setColorDepth(16);
        gCanvas.setPsram(true);
        if(!gCanvas.createSprite(135,240))M5.Display.drawString("Low memory",5,30);
    }
    if(tool==TUNER)firefly::open();
    if(bluetooth())phoneFind::open(tool==PHOTO);
    if(tool==BOTTLE){effects->bottle.initial=true;weatherApp::open(true);}
    if(tool==BALLOON){
        effects->balloon.reset();
        meterLastGood=millis();
        if(!gImuReady)gImuReady=M5.Imu.begin(&M5.In_I2C,M5.getBoard());
    }
    if(tool==GLASS)effects->glass.down=0;
    if(tool==REMOTE)pocket::remote::enter(pages.getBool("greeNext",true));
    // Reacquire the accelerometer after a long weather session.
    gAccInitialized=false;
    gImuPollAccumMs=20;
}
static void closeTool(){
    if(tool==TUNER)firefly::close();
    if(tool==REMOTE)pocket::remote::close();
    if(tool==PHOTO || tool==FIND_PHONE)phoneFind::close();
    if(tool==SKY || tool==BOTTLE)weatherApp::close();
}
static void enterPage(Page next){
    page=next;toolsPage=page==TOOLS;
    M5.Display.setRotation(0);
    if(toolsPage)openTool();
    else{
        if(!gCanvas.getBuffer()){
            gCanvas.setColorDepth(16);gCanvas.setPsram(true);
            gCanvas.createSprite(135,240);
        }
        arcade::open(gameTab);
    }
}
static void handleButtons(bool heldB,bool clickB){
    if(toolsPage && tool==BALLOON && M5.BtnA.wasPressed()){
        float x,y,z;
        auto& meter=effects->balloon;
        if(gImuReady && M5.Imu.getAccelData(&x,&y,&z))meter.sample(millis(),x,y,z);
        meter.click(millis());
    }
    if(heldB){
        if(toolsPage)closeTool();else arcade::close();
        enterPage(toolsPage?GAMES:TOOLS);
        pages.putUChar("page",page);
    }else if(page==GAMES){
        if(clickB){
            arcade::close();
            gameTab=(gameTab+1)%arcade::count;
            pages.putUChar("game",gameTab);
            arcade::open(gameTab);
        }
    }else if(clickB){
        if(toolsPage){
            closeTool();
            tool=nextTool(tool);
            pages.putUChar("tool",uint8_t(tool));
            openTool();
        }
    }else if(toolsPage && tool==REMOTE)pocket::remote::button();
    else if(bluetooth())phoneFind::button();
    else if(toolsPage && tool==TUNER)return;
    else if(M5.BtnA.wasClicked()){
        if(tool==SKY)weatherApp::refresh();
        else if(tool!=BALLOON)tapped=true;
    }
}
// Reject the short prefix so every possible result has the same number
// of 32-bit inputs, for both the die and the four decimal digits.
static uint32_t randomBelow(uint32_t limit){
    const uint32_t skip=(0u-limit)%limit;
    uint32_t value;
    do{value=esp_random();}while(value<skip);
    return value%limit;
}
static void renderTools(){
    if(tool==TUNER){firefly::tick(gCanvas);return;}
    if(bluetooth()){phoneFind::tick(gCanvas);return;}
    if(tool==SKY){weatherApp::draw();delay(5);return;}
    uint32_t now=millis();
    updateImuGravity(now-toolImu);
    toolImu=now;
    // Sample timestamps are assigned inside updateImuGravity, after the I2C read.
    now=millis();
    if(tool==BALLOON && effects->balloon.stage!=pocket::Balloon::Result){
        if(effects->balloon.fresh(now))meterLastGood=now;
        else if(now-meterLastGood>=1200u){
            gImuReady=M5.Imu.begin(&M5.In_I2C,M5.getBoard());
            gAccInitialized=false;
            gImuPollAccumMs=20;
            meterLastGood=millis();
        }
    }
    float gx=gravity.gravityX,gy=gravity.gravityY;

    uint32_t dt=now-toolFrame;
    if(dt<33 || !gCanvas.getBuffer()){delay(2);return;}
    toolFrame=now;
    pocket::Screen screen{static_cast<uint16_t*>(gCanvas.getBuffer())};
    switch(tool){
        case BOTTLE:
            effects->bottle.draw(screen,dt,gx,gy,gravity.gravityZ,gravity.imuReady,tapped,weatherApp::isRaining());
            break;
        case GLASS:
            effects->glass.draw(screen,now,dt,gx,gy,tapped);
            break;
        case DICE:{
            auto& d=effects->dice;
            if(tapped || (gPendingShake && d.age>=1000)){
                const int face=1+int(randomBelow(6));
                d.roll(face,randomBelow(pocket::Dice::scale));
            }else if(d.fraction==pocket::Dice::scale){
                d.fraction=randomBelow(pocket::Dice::scale);
            }
            d.draw(screen,dt);
            break;
        }
        case BALLOON:effects->balloon.draw(screen,now);break;
        case REMOTE:pocket::remote::render(gCanvas);break;
        default:return;
    }
    if(tool==BOTTLE)pocket::toolBar(gCanvas,"TANK  A Feed");
    if(tool==GLASS)pocket::toolBar(gCanvas,"FLIP A Reset");
    if(tool==DICE)pocket::toolBar(gCanvas,"DICE  A Roll");
    if(tool==BALLOON){
        auto stage=effects->balloon.stage;
        pocket::toolBar(gCanvas,stage==pocket::Balloon::Result?"HEIGHT":stage==pocket::Balloon::Base?"AIM AT BASE":"AIM AT TOP");
    }
    tapped=gPendingShake=false;
    gCanvas.pushSprite(0,0);
}
using Side=pocket::SideKey;
static Side side;
static Preferences systemPrefs;
static uint8_t savedRot=0;
static void resetLine(int y,const char* text,uint32_t color,int size=1){
    auto& lcd=M5.Display;
    lcd.setTextSize(size);lcd.setTextColor(color);
    lcd.drawString(text,(lcd.width()-lcd.textWidth(text))/2,y);
    lcd.setTextSize(1);
}
static void resetScreen(const char* title){
    auto& lcd=M5.Display;
    lcd.setRotation(0);lcd.fillScreen(0x09182du);
    lcd.drawRoundRect(5,8,125,224,10,0x335270u);
    lcd.fillRoundRect(47,26,41,4,2,0xff916du);
    resetLine(48,title,0xffb891u,2);
}
static void autoCancelLine(bool redraw=false){
    static int previous=-1;
    int seconds=12-int((millis()-side.shown)/1000);
    if(!redraw && seconds==previous)return;
    previous=seconds;
    char msg[24];snprintf(msg,sizeof msg,"Cancel in %ds",seconds>0?seconds:0);
    M5.Display.fillRect(9,191,117,12,0x09182du);
    resetLine(193,msg,0xffc05au);
}
static void prompt(){
    resetScreen("RESET?");
    resetLine(80,"THIS DEVICE ONLY",0x80e4d9u);
    resetLine(101,"Wi-Fi + Bluetooth",0xfff6ddu);
    resetLine(129,"IR, scores, settings",0xfff6ddu);
    resetLine(172,"Cannot be undone",0xff916du);
    autoCancelLine(true);
    resetLine(210,"A  Cancel",0x80e4d9u);
}
static void resetError(){
    resetScreen("ERROR");
    resetLine(97,"Reset incomplete",0xfff6ddu);
    resetLine(125,"Restart to retry",0xffc05au);
}
static bool localBoot(){
    if(!systemPrefs.begin("pp16system",false)){resetError();return false;}
    if(!systemPrefs.getBool("pending",false))return true;
    bool bonds=phoneFind::clearBonds();
    for(auto name:{"pp16net","pp16page","pp16arcade"}){
        Preferences pref;
        if(!pref.begin(name,false)||!pref.clear()){resetError();return false;}
        pref.end();
    }
    if(!systemPrefs.remove("pending")){resetError();return false;}
    resetScreen(bonds?"CLEARED":"CHECK BLE");
    delay(1200);ESP.restart();return false;
}
static void dismissReset(){
    M5.Display.setRotation(savedRot);
    weatherApp::invalidate();
    if(toolsPage && tool==TUNER)firefly::open();
    if(page==GAMES)arcade::resumeAfter(millis()-side.shown);
    gPendingShake=false;
    toolImu=toolFrame=millis();
    gLastLoopUs=micros();
}
static bool interceptReset(Side::Event event){
    switch(event){
    case Side::Show:
        savedRot=M5.Display.getRotation();
        if(toolsPage && tool==REMOTE)pocket::remote::close();
        if(toolsPage && tool==TUNER)firefly::close();
        prompt();break;
    case Side::Cancel:dismissReset();break;
    case Side::Confirm:
        if(systemPrefs.putBool("pending",true)){
            resetScreen("RESET");delay(80);ESP.restart();
        }else{
            resetScreen("ERROR");resetLine(100,"No data cleared",0xfff6ddu);
            delay(1800);dismissReset();
        }
        break;
    case Side::Block:
        if(side.phase==Side::Release || side.phase==Side::Armed)autoCancelLine();
        break;
    default:return false;
    }
    delay(5);return true;
}
} // namespace

void setup() {
    // 防止 ESP32-S3 USB CDC 在未连接串口监控器时阻塞开机
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
    Serial.begin(115200);
    Serial.setTxTimeoutMs(5);
#endif
    esp_log_level_set("*", ESP_LOG_NONE);

    auto cfg = M5.config();
    cfg.serial_baudrate = 0;    // 禁止 M5Unified 自动初始化串口
    cfg.internal_mic    = true;
    cfg.internal_spk    = true;
    M5.begin(cfg);
    M5.Display.setBrightness(SYSTEM_BRIGHTNESS);
    if(!localBoot())return;
#ifdef ARDUINO_ARCH_ESP32
    void* mem = ps_calloc(1, sizeof(ToolBuffers));
    if (!mem) mem = calloc(1, sizeof(ToolBuffers));
    if (!mem) {
        M5.Display.drawString("Check OPI PSRAM", 2, 20);
        return;
    }
    effects = new(mem) ToolBuffers{};
#else
    static ToolBuffers simulated;
    effects = &simulated;
#endif
    M5.Display.setRotation(0);
    M5.BtnA.setHoldThresh(300);
    M5.BtnB.setHoldThresh(300);

    // Tilt and flick input for the tools and games.
    gImuReady = M5.Imu.isEnabled();
    if (!gImuReady) {
        gImuReady = M5.Imu.begin(&M5.In_I2C,M5.getBoard());
    }
    if (gImuReady) {
        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        if (M5.Imu.getAccelData(&ax, &ay, &az)) {
            gAccX = ax; gAccY = ay; gAccZ = az;
            gAccInitialized = true;
        }
    }

    pages.begin("pp16page",false);
    uint8_t saved=pages.getUChar("tool",0);
    if(saved<=REMOTE || (saved>=BALLOON && saved<=TUNER))tool=Tool(saved);
    gameTab=pages.getUChar("game",0)%arcade::count;
    enterPage(pages.getUChar("page",0)==GAMES?GAMES:TOOLS);
    gLastLoopUs=micros();
}
void loop(){
    if(!effects){delay(100);return;}
    M5.update();
    auto nav=side.poll(millis(),M5.BtnB.isPressed(),M5.BtnA.isPressed() || M5.BtnA.wasClicked() ||
        M5.BtnPWR.isPressed() || M5.BtnPWR.wasClicked() || M5.BtnC.isPressed());
    if(interceptReset(nav))return;
    handleButtons(nav==Side::Page,nav==Side::Click);
    uint32_t now=micros(),dt=(now-gLastLoopUs)/1000;
    if(dt)gLastLoopUs=now;
    if(toolsPage)renderTools();
    else{updateImuGravity(dt);arcade::tick(gCanvas,-gAccX,gAccY,gLastLinG);}
}

// sttraveler & ChatGPT
