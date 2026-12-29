#pragma once
#include <driver/rmt_rx.h>
#include <driver/gpio.h>
#include <esp32-hal-rmt.h>
#include <atomic>
#include "ACPulse.h"
namespace pocket { namespace irhw {
constexpr int txPin=46;
constexpr gpio_num_t rxPin=GPIO_NUM_42;
static rmt_channel_handle_t channel=nullptr;
static std::atomic<int> received{-1};
static bool enabled=false,idleHigh=true,dma=false;
// RX and TX never overlap. Keep DMA buffers in internal RAM.
static DMA_ATTR rmt_symbol_word_t input[512];
static rmt_data_t output[416];
static bool IRAM_ATTR ready(rmt_channel_handle_t,const rmt_rx_done_event_data_t* evt,void*){
    received.store(int(evt->num_symbols),std::memory_order_release);
    return false;
}
inline void stop(){
    if(channel){
        if(enabled)rmt_disable(channel);
        rmt_del_channel(channel);channel=nullptr;
    }
    enabled=false;received=-1;
}
inline void enter(){
    M5.Speaker.end();
    pinMode(txPin,OUTPUT);digitalWrite(txPin,LOW);
}
inline bool arm(){
    received=-1;
    memset(input,0,sizeof input);
    rmt_receive_config_t range{};
    range.signal_range_min_ns=1000;
    range.signal_range_max_ns=64000000;
    return channel && rmt_receive(channel,input,sizeof input,&range)==ESP_OK;
}
inline bool beginReceiver(bool useDma){
    stop();
    rmt_rx_channel_config_t cfg{};
    cfg.gpio_num=rxPin;cfg.clk_src=RMT_CLK_SRC_DEFAULT;
    cfg.resolution_hz=500000;cfg.mem_block_symbols=useDma?512:192;
    cfg.flags.with_dma=useDma;
    dma=useDma;
    if(rmt_new_rx_channel(&cfg,&channel)!=ESP_OK)return false;
    rmt_rx_event_callbacks_t cbs{};cbs.on_recv_done=ready;
    if(rmt_rx_register_event_callbacks(channel,&cbs,nullptr)!=ESP_OK || rmt_enable(channel)!=ESP_OK){
        stop();return false;
    }
    enabled=true;delay(2);
    unsigned high=0;
    for(int i=0;i<25;i++){high+=gpio_get_level(rxPin);delayMicroseconds(48);}
    idleHigh=high>12;
    if(!arm()){stop();return false;}
    return true;
}
inline bool start(){
    M5.Speaker.end();
    // StickS3: PM1 GPIO3 is the amplifier enable. End may already be a no-op.
    M5.In_I2C.bitOff(0x6e,0x11,0x08,100000);
    delay(18);
    if(M5.In_I2C.readRegister8(0x6e,0x11,100000)&8)return false;
    return beginReceiver(true) || beginReceiver(false);
}
// USB diagnostic: verify resource allocation, callbacks and arming. Does not
// transmit, change the current UI, touch the amplifier or keep captured data.
inline void probe(){
    if(channel){Serial.println("IR34 PROBE BUSY");return;}
    bool ok=beginReceiver(true) || beginReceiver(false);
    stop();
    Serial.printf("IR34 PROBE rx=%d dma=%d idle=%d\n",ok,dma,idleHigh);
}
inline int count(){return received.load(std::memory_order_acquire);}
inline bool send(ac::View v){
    stop();
    size_t n=ac::encode(v,output,sizeof output/sizeof *output);
    if(!n || !rmtInit(txPin,RMT_TX_MODE,RMT_MEM_NUM_BLOCKS_4,1000000))return false;
    bool ok=rmtSetEOT(txPin,0) && rmtSetCarrier(txPin,true,false,38000,.33f)
        && rmtWrite(txPin,output,n,1000);
    rmtDeinit(txPin);
    pinMode(txPin,OUTPUT);digitalWrite(txPin,LOW);
    return ok;
}
} }
