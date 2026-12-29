/*
  Select a serial USB profile. Open the serial monitor at 115200 baud.
  Send p123i to simulate playback, three edits, then idle. Only the value 3 is stored.
  Send l45u to hold and release storage ownership. Send f6 to retry 6.
  The destination is RAM. This example never opens a file or touches the card.
*/
#include <DeferredSave.h>

DeferredSave<uint8_t> volumeSave;
bool playing = false;
bool storageLocked = false;
bool failNext = false;
uint8_t storedVolume;
uint32_t failureTime;
bool retryWaiting = false;

bool storeVolume(const uint8_t& value) {
    if (failNext) {
        failNext = false;
        return false;
    }
    storedVolume = value;
    return true;
}

void setup() {
    Serial.begin(115200);
}

void loop() {
    if (Serial.available()) {
        int c = Serial.read();
        if (c >= '0' && c <= '9') {
            bool replaced = volumeSave.queue(c - '0');
            Serial.println(replaced ? "Replaced pending value" : "Queued");
        }
        if (c == 'p') playing = true;
        if (c == 'i') playing = false;
        if (c == 'l') storageLocked = true;
        if (c == 'u') storageLocked = false;
        if (c == 'f') failNext = true;
    }

    if (retryWaiting && millis() - failureTime < 1000) return;
    DeferredSaveResult result = volumeSave.service(playing, storageLocked, storeVolume);
    if (result == DeferredSaveResult::Failed) {
        failureTime = millis();
        retryWaiting = true;
        Serial.println("Commit failed. Retrying after one second of backoff.");
    } else if (result == DeferredSaveResult::Saved) {
        retryWaiting = false;
        Serial.print("Stored in RAM ");
        Serial.println(storedVolume);
    }
}
