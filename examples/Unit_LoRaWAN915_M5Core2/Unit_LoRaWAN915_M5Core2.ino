/*
*******************************************************************************
* Copyright (c) 2022 by M5Stack
*                  Equipped with M5Core2 sample source code
*                          配套  M5Core2 示例源代码
* Visit for more information: https://docs.m5stack.com/en/unit/lorawan915
* 获取更多资料请访问: https://docs.m5stack.com/zh_CN/unit/lorawan915
*
* Product: LoRaWAN915.
* Date: 2022/8/19
*******************************************************************************
  Please connect to Port C,请连接端口C
*/

#include "M5Core2.h"
#undef USE_M5_FONT_CREATOR  // M5Core2 already declares EncodeRange.
#include <M5GFX.h>
#include "M5_LoRaWAN.h"
#include "freertos/queue.h"

// U115 (US915). Match the channel plan to your module and network.
// Check local channel, antenna, power and airtime limits before enabling TX.
// Check module auto-join separately. This switch only controls the sketch.
constexpr bool kEnableTx = false;

// Enter your own OTAA credentials in hexadecimal.
constexpr char kDevEui[] = "";  // 16 hex digits
constexpr char kAppEui[] = "";  // 16 hex digits
constexpr char kAppKey[] = "";  // 32 hex digits

M5GFX display;
M5Canvas canvas(&display);
M5_LoRaWAN LoRaWAN;
bool radioReady = false;

bool validHex(const char* value, size_t length)
{
    return strlen(value) == length && strspn(value, "0123456789ABCDEFabcdef") == length;
}

bool configAccepted(int expectedReplies)
{
    String reply = LoRaWAN.waitMsg(1000);
    if (reply.indexOf("ERR") != -1) return false;

    reply.replace("\r", "");
    reply += "\n";
    int start = 0;
    for (int end = reply.indexOf('\n'); end >= 0; end = reply.indexOf('\n', start)) {
        if (reply.substring(start, end) == "OK") --expectedReplies;
        start = end + 1;
    }
    return expectedReplies == 0;
}

void setup()
{
    M5.begin();
    display.begin();
    display.setTextSize(2);
    canvas.setColorDepth(1);  // mono color
    canvas.createSprite(display.width(), display.height());
    canvas.setTextSize((float)canvas.width() / 160);
    canvas.setTextScroll(true);
    if (!kEnableTx) {
        display.println("TX disabled. Check local limits before setting kEnableTx to true.");
        return;
    }
    if (!validHex(kDevEui, 16) || !validHex(kAppEui, 16) || !validHex(kAppKey, 32)) {
        display.println("Set valid OTAA credentials before enabling TX.");
        return;
    }

    LoRaWAN.Init(&Serial2, 13, 14);
    delay(100);
    if (!LoRaWAN.checkDeviceConnect()) {
        display.println("LoRaWAN module unavailable. TX disabled.");
        return;
    }

    LoRaWAN.writeCMD("AT+ILOGLVL=0\r\n");
    LoRaWAN.configOTAA(kDevEui, kAppEui, kAppKey, "2");
    // One log setting and five activation settings.
    if (!configAccepted(6)) {
        display.println("Activation settings rejected. TX disabled.");
        return;
    }

    LoRaWAN.setClass("2");
    LoRaWAN.writeCMD("AT+CWORKMODE=2\r\n");

    // LoRaWAN915
    // TX Freq
    // 902.3
    // 902.5
    // 902.7
    // 902.9
    // 903.1
    // 903.3
    // 903.5
    // 903.7
    // MASK 0000 0000 0000 0001 | 0x0001
    LoRaWAN.setFreqMask("0001");

    // RX Freq
    // 923.3 - (RX1)
    // 923.9 - (RX1)
    // 924.5 - (RX1)
    // 925.1 - (RX1)
    // 925.7 - (RX1)
    // 926.3 - (RX1)
    // 926.9 - (RX1)
    // 927.5 - (RX1)
    // 923.3 - (RX2)   | 923300000
    LoRaWAN.setRxWindow("923300000");

    // Class, work mode, RX2 window and channel mask.
    if (!configAccepted(4)) {
        display.println("LoRaWAN configuration failed. TX disabled.");
        return;
    }

    // Request one join and disable auto-join.
    LoRaWAN.writeCMD("AT+CJOIN=1,0,10,1\r\n");
    radioReady = true;
}

enum systemstate {
    kWaitJoin = 0,
    kSending,
    kWaitSend,
    kEnd,
};
int system_fsm = kWaitJoin;

int loraWanSendNUM = -1;
int loraWanSendCNT = -1;

String waitReceive()
{
    String recvStr;
    do {
        recvStr = Serial2.readStringUntil('\n');
    } while (recvStr.length() == 0);
    canvas.println(recvStr);
    return recvStr;
}

void loop()
{
    if (!radioReady) {
        delay(1000);
        return;
    }

    String recvStr = waitReceive();
    if (system_fsm == kWaitJoin && recvStr.indexOf("+CJOIN:") != -1) {
        if (recvStr.indexOf("+CJOIN:OK") != -1) {
            canvas.println("LoRaWAN joined.");
            system_fsm = kSending;
        } else {
            canvas.println("LoRaWAN join failed.");
            system_fsm = kEnd;
        }
    } else if (system_fsm == kWaitSend && recvStr.indexOf("OK+RECV") != -1) {
        system_fsm = kEnd;
        char strbuff[128];
        if (loraWanSendCNT == 1 && loraWanSendNUM == 8) {
            sprintf(strbuff, "TX OK CNT: %d", loraWanSendCNT);
            canvas.print(strbuff);
        } else {
            sprintf(strbuff, "TX FAILED NUM:%d CNT:%d", loraWanSendNUM, loraWanSendCNT);
            canvas.print(strbuff);
        }
    } else if (recvStr.indexOf("OK+SEND") != -1) {
        String snednum = recvStr.substring(8);
        canvas.printf(" [ INFO ] SEND NUM %s \r\n", snednum.c_str());
        loraWanSendNUM = snednum.toInt();
    } else if (recvStr.indexOf("OK+SENT") != -1) {
        String snedcnt = recvStr.substring(8);
        canvas.printf(" [ INFO ] SEND CNT %s \r\n", snedcnt.c_str());
        loraWanSendCNT = snedcnt.toInt();
    }

    if (system_fsm == kSending) {
        canvas.println("Sending test uplink");
        // One confirmed uplink containing the eight bytes of "M5STACK!".
        LoRaWAN.writeCMD("AT+DTRX=1,1,8,4D35535441434B21\r\n");
        system_fsm = kWaitSend;
    }
    canvas.pushSprite(0, 0);
    delay(10);
}
