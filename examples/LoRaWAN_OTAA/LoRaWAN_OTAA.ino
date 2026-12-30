#include "M5_LoRaWAN.h"
#include "M5Stack.h"

// U117 (EU868) by default. Match the RX2 window and channel mask to the module and network.
// Check local channel, antenna, power and airtime limits before enabling TX.
// Check module auto-join separately. This switch only controls the sketch.
constexpr bool kEnableTx = false;

// Enter your own OTAA credentials in hexadecimal.
constexpr char kDevEui[] = "";  // 16 hex digits
constexpr char kAppEui[] = "";  // 16 hex digits
constexpr char kAppKey[] = "";  // 32 hex digits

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
    if (!kEnableTx) {
        Serial.println("TX disabled. Check local limits before setting kEnableTx to true.");
        return;
    }
    if (!validHex(kDevEui, 16) || !validHex(kAppEui, 16) || !validHex(kAppKey, 32)) {
        Serial.println("Set valid OTAA credentials before enabling TX.");
        return;
    }

    LoRaWAN.Init(&Serial2, 16, 17);
    delay(100);
    if (!LoRaWAN.checkDeviceConnect()) {
        Serial.println("LoRaWAN module unavailable. TX disabled.");
        return;
    }

    LoRaWAN.writeCMD("AT+ILOGLVL=0\r\n");
    LoRaWAN.configOTAA(kDevEui, kAppEui, kAppKey, "2");
    // One log setting and five activation settings.
    if (!configAccepted(6)) {
        Serial.println("Activation settings rejected. TX disabled.");
        return;
    }

    LoRaWAN.setClass("2");
    LoRaWAN.writeCMD("AT+CWORKMODE=2\r\n");

    // LoRaWAN470
    // LoRaWAN.setRxWindow("505300000");

    // LoRaWAN868
    LoRaWAN.setRxWindow("869525000");

    // LoRaWAN915
    // LoRaWAN.setRxWindow("923300000");

    // LoRaWAN470 TX Freq
    // 486.3
    // 486.5
    // 486.7
    // 486.9
    // 487.1
    // 487.3
    // 487.5
    // 487.7
    // MASK 0000 0100 0000 0000 | 0x0400
    // LoRaWAN.setFreqMask("0400");

    // LoRaWAN868 TX Freq
    // 868.1 - SF7BW125 to SF12BW125
    // 868.3 - SF7BW125 to SF12BW125 and SF7BW250
    // 868.5 - SF7BW125 to SF12BW125
    // 867.1 - SF7BW125 to SF12BW125
    // 867.3 - SF7BW125 to SF12BW125
    // 867.5 - SF7BW125 to SF12BW125
    // 867.7 - SF7BW125 to SF12BW125
    // 867.9 - SF7BW125 to SF12BW125
    // 868.8 - FSK
    LoRaWAN.setFreqMask("0001");

    // LoRaWAN915 TX Freq
    // 902.3
    // 902.5
    // 902.7
    // 902.9
    // 903.1
    // 903.3
    // 903.5
    // 903.7
    // MASK 0000 0000 0000 0001 | 0x0001
    // LoRaWAN.setFreqMask("0001");

    // Class, work mode, RX2 window and channel mask.
    if (!configAccepted(4)) {
        Serial.println("LoRaWAN configuration failed. TX disabled.");
        return;
    }

    // Request one join and disable auto-join.
    LoRaWAN.writeCMD("AT+CJOIN=1,0,10,1\r\n");
    if (LoRaWAN.waitMsg(15000).indexOf("+CJOIN:OK") == -1) {
        Serial.println("Join failed or timed out. Uplink skipped.");
        return;
    }

    // Send one confirmed uplink containing the seven bytes of "M5STACK".
    LoRaWAN.writeCMD("AT+DTRX=1,1,7,4D35535441434B\r\n");
    radioReady = true;
}

void loop()
{
    if (!radioReady) {
        delay(1000);
        return;
    }

    String response = LoRaWAN.receiveMsg();
    if (response != "") {
        Serial.println("Received: ");
        Serial.println(response);
    }
}
