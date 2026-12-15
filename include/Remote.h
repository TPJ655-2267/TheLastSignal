#pragma once
void handleKey(int k);

void reply(int code, const char* message) {
    web.send(code, "text/plain", message);
}

void runTest(char key) {
    if (!isTest || (key != '0' && (heldMs || digitalRead(RED_BUTTON_PIN)==LOW))) {
        reply(403, "Only available in Test with Security released");
        return;
    }
    if (key == '0') {
        handleKey('0');
        reply(200, "Stopped and locked");
        return;
    }
    if (running || hallTest || servoActive || vibActive) {
        reply(409, "Busy. Stop first.");
        return;
    }
    if (!key || !strchr("PKI+-ABCMH12N", key)) {
        reply(400, "Unknown command");
        return;
    }
    if (key == 'P' && digitalRead(RED_BUTTON_PIN)==LOW) {
        reply(409, "Release the red button first");
        return;
    }
    if (strchr("ABCNMH12", key) &&
        (!armed || millis()-armedAt >= 60000 || digitalRead(RED_BUTTON_PIN)==LOW)) {
        reply(409, "Enable outputs first");
        return;
    }
    handleKey(key);
    reply(200, key=='P' ? "Enabled for 60 seconds" : "Command sent. Check the radio.");
}

void remoteRequest() {
    if (web.header("X-TX04") != "panel") {
        reply(403, "Use the local dashboard");
        return;
    }
    String command = web.arg("key");
    if (command.length()!=1) {
        reply(400, "Expected one command");
        return;
    }
    runTest(command[0]);
}
