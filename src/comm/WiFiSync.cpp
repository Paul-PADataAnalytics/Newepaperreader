#include "WiFiSync.h"
#include "AppComm.h"
#include "PowerManager.h"
#include "reader/AppStorage.h"
#include "reader/FileBrowser.h"

#ifndef NATIVE_TESTING
#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <SD.h>
#include <WiFi.h>

namespace {

AsyncWebServer server(80);
bool s_running = false;
bool s_uploadActive = false;
bool s_uploadFailed = false;
std::string s_token;
std::string s_uploadPath;
std::string s_uploadPart;
std::string s_uploadError;
size_t s_received = 0;
size_t s_expected = 0;
uint32_t s_startedMs = 0;
uint32_t s_lastActivityMs = 0;
File s_file;
const uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000;
const uint32_t WIFI_SESSION_TIMEOUT_MS = 600000;

bool supportedBookName(const String& name) {
    String lower = name;
    lower.toLowerCase();
    return !lower.isEmpty() &&
           lower.indexOf('/') < 0 && lower.indexOf('\\') < 0 &&
           lower.indexOf("..") < 0 &&
           (lower.endsWith(".epub") || lower.endsWith(".txt") ||
            lower.endsWith(".md") || lower.endsWith(".rtf"));
}

void closeUpload(bool removePart) {
    if (s_file) s_file.close();
    if (removePart && !s_uploadPart.empty() && SD.exists(s_uploadPart.c_str())) {
        SD.remove(s_uploadPart.c_str());
    }
    s_uploadActive = false;
}

void sendJson(AsyncWebServerRequest* request, int code, const char* body) {
    AsyncWebServerResponse* response = request->beginResponse(code, "application/json", body);
    response->addHeader("Connection", "close");
    request->send(response);
}

bool authorized(AsyncWebServerRequest* request) {
    return request->hasHeader("X-NER-Token") &&
           std::string(request->header("X-NER-Token").c_str()) == s_token;
}

void finishUpload() {
    if (s_file) {
        s_file.flush();
        s_file.close();
    }
    if (s_uploadFailed || s_received != s_expected) {
        closeUpload(true);
        s_uploadError = "Incomplete upload";
        return;
    }
    if (SD.exists(s_uploadPath.c_str())) SD.remove(s_uploadPath.c_str());
    if (!SD.rename(s_uploadPart.c_str(), s_uploadPath.c_str())) {
        closeUpload(true);
        s_uploadError = "Could not save file";
        return;
    }
    const std::string path = s_uploadPath.c_str();
    s_uploadPart.clear();
    s_uploadActive = false;
    AppComm::libraryFileAddedExternally(path, (uint32_t)s_received);
    Serial.printf("[WiFi] upload complete: %s (%u bytes)\n",
                  s_uploadPath.c_str(), (unsigned)s_received);
}

void installRoutes() {
    server.reset();
    server.on("/health", HTTP_GET, [](AsyncWebServerRequest* request) {
        if (!authorized(request)) {
            sendJson(request, 403, "{\"ok\":false,\"error\":\"Invalid token\"}");
            return;
        }
        sendJson(request, 200, "{\"ok\":true}");
    });
    server.on(
        "/upload", HTTP_POST,
        [](AsyncWebServerRequest* request) {
            if (!authorized(request)) {
                closeUpload(true);
                sendJson(request, 403, "{\"ok\":false,\"error\":\"Invalid token\"}");
                return;
            }
            if (s_uploadFailed || !s_uploadError.empty() || !s_uploadPath.length() ||
                s_received != s_expected) {
                const String message = s_uploadError.empty() ? "Upload failed" : String(s_uploadError.c_str());
                sendJson(request, 400, ("{\"ok\":false,\"error\":\"" + message + "\"}").c_str());
                return;
            }
            sendJson(request, 200, "{\"ok\":true}");
        },
        nullptr,
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len,
           size_t index, size_t total) {
            s_lastActivityMs = millis();
            if (!authorized(request)) {
                s_uploadFailed = true;
                s_uploadError = "Invalid token";
                return;
            }
            if (index == 0) {
                const String name = request->hasParam("name") ? request->arg("name") : String();
                if (!supportedBookName(name) || total == 0 || total > 128u * 1024u * 1024u) {
                    s_uploadFailed = true;
                    s_uploadError = "Invalid upload";
                    return;
                }
                closeUpload(true);
                s_uploadActive = true;
                s_uploadFailed = false;
                s_uploadError.clear();
                s_uploadPath = std::string("/books/") + name.c_str();
                s_uploadPart = "/books/.wifi-upload.part";
                if (SD.exists(s_uploadPart.c_str())) SD.remove(s_uploadPart.c_str());
                s_file = SD.open(s_uploadPart.c_str(), FILE_WRITE);
                if (!s_file) {
                    s_uploadFailed = true;
                    s_uploadError = "Could not create file";
                    return;
                }
                s_expected = total;
                s_received = 0;
                Serial.printf("[WiFi] receiving %s (%u bytes)\n",
                              s_uploadPath.c_str(), (unsigned)s_expected);
            }
            if (!s_uploadActive || s_file.write(data, len) != len) {
                s_uploadFailed = true;
                s_uploadError = "SD card write failed";
                closeUpload(true);
                return;
            }
            s_received += len;
            if (index + len >= total) finishUpload();
        });
}

} // namespace

namespace WiFiSync {

bool start(const std::string& ssid, const std::string& password,
           const std::string& token, std::string& ip, std::string& error) {
    error.clear();
    ip.clear();
    if (ssid.empty() || token.empty()) {
        error = "Wi-Fi credentials and token are required";
        return false;
    }
    if (token.size() < 16 || token.size() > 64) {
        error = "Invalid transfer token";
        return false;
    }
    if (s_running) {
        ip = WiFi.localIP().toString().c_str();
        return true;
    }

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.begin(ssid.c_str(), password.c_str());
    const uint32_t begin = millis();
    while (WiFi.status() != WL_CONNECTED &&
           (millis() - begin) < WIFI_CONNECT_TIMEOUT_MS) {
        delay(50);
    }
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        error = "Reader could not join Wi-Fi";
        return false;
    }

    s_token = token;
    s_running = true;
    s_startedMs = s_lastActivityMs = millis();
    closeUpload(true);
    s_uploadError.clear();
    s_uploadPath.clear();
    s_uploadPart.clear();
    installRoutes();
    server.begin();
    PowerManager::setBusy(PowerManager::BUSY_WIFI_SESSION, true);
    ip = WiFi.localIP().toString().c_str();
    Serial.printf("[WiFi] upload server ready at http://%s/\n", ip.c_str());
    return true;
}

void stop() {
    if (!s_running && WiFi.getMode() == WIFI_OFF) return;
    server.end();
    closeUpload(true);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    s_running = false;
    s_token.clear();
    PowerManager::setBusy(PowerManager::BUSY_WIFI_SESSION, false);
    Serial.println("[WiFi] upload server stopped");
}

void poll() {
    if (!s_running) return;
    const uint32_t now = millis();
    if (now - s_startedMs >= WIFI_SESSION_TIMEOUT_MS ||
        (s_uploadActive && now - s_lastActivityMs >= 30000)) {
        stop();
    }
}

bool isRunning() {
    return s_running;
}

} // namespace WiFiSync

#else

namespace WiFiSync {

bool start(const std::string&, const std::string&, const std::string&,
           std::string& ip, std::string& error) {
    ip.clear();
    error = "Wi-Fi uploads are unavailable in the native simulator";
    return false;
}
void stop() {}
void poll() {}
bool isRunning() { return false; }

} // namespace WiFiSync

#endif
