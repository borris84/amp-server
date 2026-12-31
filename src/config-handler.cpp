/**
 * Copyright (C) 2025, Bruce MacKinnon KC1FSZ
 * Copyright (C) 2026, Patrick Perdue, N2DYI
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#include <stdexcept>
#include <cstring>

#include "sound-map.h"
#include "serial-map.h"

// amp-core
#include "WebUi.h"
#include "LineIAX2.h"
#include "AppTokenSourceCurl.h"
#include "IAX2Util.h"
#include "LineUsb.h"
#include "NoiseReducer.h"
#include "LineSDRC.h"
#include "SignalIn.h"
#include "SignalOut.h"
#include "Bridge.h"

// amp-server
#include "LocalAuthenticatorStd.h"
#include "config-handler.h"

using namespace std;

namespace kc1fsz {
    namespace amp {

bool getCfgString(json cfg, const char* name, std::function<void(const char* c)> f) {
    if (cfg.contains(name) && cfg[name].is_string()) {
        f(cfg[name].get<std::string>().c_str());
        return true;
    } else {
        return false;
    }
}

bool getCfgUint(json cfg, const char* name, std::function<void(unsigned u)> f) {
    if (cfg.contains(name) && cfg[name].is_string()) {
        try {
            int u = std::stoi(cfg[name].get<std::string>());
            f(u);
            return true;
        } catch (std::invalid_argument&) {
            return false;
        }
    } else {
        return false;
    }
}

/**
 * Connects a signal (SignalIn or SignalOut) to the device in the configuration, ex: 
 * "usbaud 1-1.2" (the HID interface of a USB sound device) or "usbser 1-1.1" (a USB 
 * serial port). The name is where the device is plugged in: its /dev name can change
 * when it's plugged in again, so it is looked up each time.
 */
template<typename Signal>
static void connectSignal(Log& log, Signal& signal, const char* what, const string& device, 
    const string& signalName, bool invert) {
    int rc = signal.connect([&log, &signal, what, device, signalName, invert](bool retry) {
        // (the lookup is chatty, and it can happen every few seconds)
        static Log quiet([](const char*, const char*, const char*) { });
        string dev;
        int rc;
        const bool hid = device.starts_with("usbaud ");
        if (hid) 
            rc = resolveUSBHIDDevice(retry ? quiet : log, device.substr(7).c_str(), dev);
        else if (device.starts_with("usbser "))
            rc = resolveUSBSerialDevice(device.substr(7).c_str(), dev);
        else 
            rc = -20;
        if (rc < 0) {
            if (!retry)
                log.error("Unable to resolve %s device [%s] %d", what, device.c_str(), rc);
            return rc;
        }
        if (!retry)
            log.important("%s [%s] mapped to [%s], signal %s%s", what, device.c_str(), dev.c_str(), 
                signalName.c_str(), invert ? " (inverted)" : "");
        return hid ? signal.openHid(dev.c_str(), signalName.c_str()) :
            signal.openSerial(dev.c_str(), signalName.c_str());
    });
    if (rc < 0)
        log.error("%s isn't connected (%d), trying again until it is", what, rc);
}

/**
 * This function is solely responsible for taking the configuration document (JSON)
 * and applying it to the entire system. This will be called at startup and at
 * any time that the configuration is changed.
 */
int configHandler(Log& log, const json& cfg, WebUi& webUi, LineIAX2& iax2Channel1, 
    AppAuthValidator& appAuthValidator, AppTokenSourceCurl& appTokenSource,
    LocalRegistryStd& locReg, LocalAuthenticatorStd& locAuth,
    LineUsb& radio2, SignalIn& signalIn, SignalOut& signalOut, Bridge& bridge10, 
    LineSDRC& sdrcLine5, int iaxPortOverride) {

    // Transfer the new configuration into the various places it is needed
    webUi.setConfig(cfg);

    //iax2Channel1.setDNSRoot(getenv("AMP_ASL_DNS_ROOT"));

    // Pull out each part of the configuration document and route it to the correct
    // application object.

    getCfgString(cfg, "callsign", [&radio2](const char* c) { radio2.setCallsign(c); });
    getCfgUint(cfg, "hangDelay",  [&radio2](unsigned i) { radio2.setHangDelay(i); });
    getCfgString(cfg, "courtesyEnable", [&radio2](const char* c) { 
        radio2.setCourtesyEnabled(strcmp(c, "1") == 0); });
    getCfgString(cfg, "courtesyToneLocal", [&radio2](const char* c) { 
        radio2.setCourtesyTone(LineRadio::COURTESY_LOCAL, c); });
    getCfgString(cfg, "courtesyToneRemote", [&radio2](const char* c) { 
        radio2.setCourtesyTone(LineRadio::COURTESY_REMOTE, c); });
    getCfgString(cfg, "courtesyToneUnlinked", [&radio2](const char* c) { 
        radio2.setCourtesyTone(LineRadio::COURTESY_UNLINKED, c); });
    getCfgString(cfg, "courtesyToneMonitor", [&radio2](const char* c) { 
        radio2.setCourtesyTone(LineRadio::COURTESY_MONITOR, c); });
    getCfgString(cfg, "rxDenoise", [&radio2](const char* c) { 
        radio2.setCaptureFilter(strcmp(c, "1") == 0 ? std::make_unique<amp::NoiseReducer>() : nullptr); });
    getCfgString(cfg, "dtmfMute", [&radio2](const char* c) { radio2.setDtmfMute(strcmp(c, "1") == 0); });
    getCfgUint(cfg, "courtesyDelay",  [&radio2](unsigned i) { radio2.setCourtesyDelay(i); });
    getCfgUint(cfg, "rxDelay",  [&radio2](unsigned i) { radio2.setCaptureDelay(i); });
    getCfgUint(cfg, "rxStartTrim",  [&radio2](unsigned i) { radio2.setCaptureStartTrim(std::min(i, 1000u)); });

    getCfgString(cfg, "node", [&log, &bridge10, &iax2Channel1](const char* localNode) {
        if (localNode[0] != 0) {
            log.important("Local node is %s", localNode);
            bridge10.setLocalNodeNumber(localNode);
            // #### TODO: MULTIPLE NODES AS SOME POINT
            iax2Channel1.setPokeNodeNumber(localNode);
        }
    });

    // Node or app login (loginMode): as an app, this calls nodes with the
    // AllStarLink account's call sign and password (ASL002) and has no node 
    // number: it isn't registered, and it is known by the call sign
    {
        auto str = [&cfg](const char* k) {
            return cfg.contains(k) && cfg[k].is_string() ? cfg[k].get<std::string>() : std::string();
        };
        const string identity = WebUi::localIdentity(cfg);
        if (str("loginMode") == "app") {
            const char* url = getenv("AMP_APPAUTH_REQUEST_URL");
            appTokenSource.configure(identity, str("appPassword"), str("appClientId"),
                str("appTokenUrl").empty() ? (url ? url : "") : str("appTokenUrl"));
            iax2Channel1.setAppLogin(&appTokenSource, identity.c_str());
            if (!identity.empty())
                bridge10.setLocalNodeNumber(identity.c_str());
            if (identity.empty() || str("appPassword").empty())
                log.error("App login needs the AllStarLink call sign and password");
            else
                log.important("App login: calls go as %s (no node number)", identity.c_str());
        }
        else
            iax2Channel1.setAppLogin(nullptr, "");
    }

    // Kerchunk filter configuration
    if (cfg.contains("kfnodes")) {
        // The nodes are comma-separated
        string kfnodes = cfg["kfnodes"].get<std::string>();
        vector<string> l;
        // This is a comma-delimited list
        std::istringstream tokenStream(kfnodes);
        string token;
        while (std::getline(tokenStream, token, ',')) {
            trim(token);
            if (token.empty())
                continue;
            l.push_back(token);
        }
        bridge10.setKerchunkFilterNodes(l);
    }

    if (cfg.contains("kfdelay")) {
        // The nodes are comma-separated
        string kfdelay = cfg["kfdelay"].get<std::string>();
        bridge10.setKerchunkFilterDelayMs(stoi(kfdelay));
    }

    if (cfg.contains("callsign"))
        iax2Channel1.setCallSign(cfg["callsign"].get<std::string>().c_str());
    if (cfg.contains("privateKey"))
        iax2Channel1.setPrivateKey(cfg["privateKey"].get<std::string>().c_str());

    getCfgString(cfg, "authFile", [&locAuth](const char* c) { locAuth.load(c); });

    // ASL App Authentication (apps such as RepeaterPhone, DVSwitch Mobile).
    // Opt-in since it allows any validated ASL account to connect.
    bool appAuth = false;
    getCfgString(cfg, "appAuth", [&appAuth](const char* c) { appAuth = strcmp(c, "1") == 0; });
    iax2Channel1.setAppAuthValidator(appAuth ? &appAuthValidator : 0);
    log.info("App connections %s", appAuth ? "enabled" : "disabled");

    // Optional G.722 CODEC
    // The CODECs offered and their order (ConfigPoller fills it in, Opus first)
    std::string priority = "opus,slin16,slin8,g726,ulaw";
    getCfgString(cfg, "codecPriority", [&priority](const char* c) { priority = c; });
    std::vector<uint64_t> codecs;
    std::string codecErr;
    if (!parseCodecPriority(priority, codecs, codecErr)) {
        log.error("codecPriority: %s; using opus,slin16,slin8,g726,ulaw", codecErr.c_str());
        parseCodecPriority("opus,slin16,slin8,g726,ulaw", codecs, codecErr);
    }
    setCodecPriority(codecs);
    log.info("CODECs offered, in order: %s", codecPriorityString().c_str());

    int iaxPort = iaxPortOverride;
    if (iaxPort == 0) {
        if (!cfg["iaxPort"].is_string())
            throw invalid_argument("iaxPort is missing/invalid");
        iaxPort = std::stoi(cfg["iaxPort"].get<std::string>());
    }
    
    int rc = iax2Channel1.open(AF_INET, iaxPort);
    if (rc < 0) 
        log.error("Failed to open IAX2 line %d", rc);
    else
        log.important("Opened IAX connection on port %d", iaxPort);

    /*
    //if (!cfg["sdrcSerialDevice"].is_string()) {
        rc = sdrcLine5.open("/dev/ttyUSB0");
        if (rc < 0) {
            log.error("Failed to open SDRC line %d", rc);
        }
    //}
    */
    
    string setupMode = cfg["setupMode"].get<std::string>();

    // ----- ASL Compatibility Mode -----------------------------------

    if (setupMode.empty() || setupMode == "0") {

        // Resolve the audio device
        string aslAudioDevice = cfg["aslAudioDevice"].get<std::string>();
        if (aslAudioDevice.starts_with("usbaud ")) {
            int alsaCard;
            string ossDevice;
            // The leading "usbaud " is not part of the query that this function can handle
            int rc2 = resolveUSBSoundDevice(aslAudioDevice.substr(7).c_str(), alsaCard, ossDevice);
            if (rc2 < 0) {
                log.error("Unable to resolve audio device [%s] %d", aslAudioDevice.c_str(), rc2);
            } 
            else {
                log.important("Audio device [%s] mapped to ALSA card %d", aslAudioDevice.c_str(), alsaCard);                         

                // NOTE: ASL uses 0-1000 scale
                if (!cfg["aslTxMixASet"].is_string())
                    throw invalid_argument("aslTxMixASet is missing/invalid");
                int txMixASet = std::stoi(cfg["aslTxMixASet"].get<std::string>());

                if (!cfg["aslTxMixBSet"].is_string())
                    throw invalid_argument("aslTxMixBSet is missing/invalid");
                int txMixBSet = std::stoi(cfg["aslTxMixBSet"].get<std::string>());
                
                if (!cfg["aslRxMixerSet"].is_string())
                    throw invalid_argument("aslRxMixerSet is missing/invalid");
                int rxMixerSet = std::stoi(cfg["aslRxMixerSet"].get<std::string>());

                if (!cfg["duplexmode"].is_string())
                    throw invalid_argument("duplexmode is missing/invalid");
                int duplexMode = std::stoi(cfg["duplexmode"].get<std::string>());

                if (!cfg["echogain"].is_string())
                    throw invalid_argument("echogain is missing/invalid");
                float echoGainDb = std::stof(cfg["echogain"].get<std::string>());

                // duplexmode 1: the program plays what it hears, 2: the sound card does that itself
                int hwSidetoneDb = 0;
                getCfgString(cfg, "hwsidetonegain", [&hwSidetoneDb](const char* c) { hwSidetoneDb = atoi(c); });
                rc = radio2.open(alsaCard, txMixASet, txMixBSet, rxMixerSet, duplexMode == 1,
                    echoGainDb, duplexMode == 2, hwSidetoneDb);
                if (rc < 0) {
                    if (rc == -12)
                        log.error("Unable to open sound device, busy");
                    else 
                        log.error("Unable to open sound device");
                    return -1;
                }
            }
        }

        // The COS and PTT signals. A device that isn't there (or goes away later) is 
        // looked for until it's back, and one signal doesn't keep the other from working.
        auto str = [&cfg](const char* k) {
            return cfg.contains(k) && cfg[k].is_string() ? cfg[k].get<std::string>() : std::string();
        };
        const string aslCosDevice = str("aslCosDevice"), aslCosSignal = str("aslCosSignal");
        signalIn.setInvert(str("aslCosInvert") == "1");
        if (!aslCosDevice.empty())
            connectSignal(log, signalIn, "COS", aslCosDevice, aslCosSignal, str("aslCosInvert") == "1");
        else
            signalIn.close();

        // Deal with signal inversion first because the open will assert the initial 
        // state of the signal.
        const string aslPttDevice = str("aslPttDevice"), aslPttSignal = str("aslPttSignal");
        signalOut.setInvert(str("aslPttInvert") == "1");
        if (!aslPttDevice.empty())
            connectSignal(log, signalOut, "PTT", aslPttDevice, aslPttSignal, str("aslPttInvert") == "1");
        else
            signalOut.close();
    }
    else {
        log.error("Setup mode invalid: %s", setupMode.c_str());
        return -1;
    }

    return 0;
}

    }
}