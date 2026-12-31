/**
 * Copyright (C) 2026, Ampersand project contributors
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
#include <sys/stat.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>

#include "kc1fsz-tools/Log.h"

#include "sound-map.h"
#include "serial-map.h"

#include "node-check.h"

using namespace std;
using json = nlohmann::json;

namespace kc1fsz {
    namespace amp {

using Level = NodeCheck::Level;

static const char* SERVICE_FILE = "/var/lib/amp-server/amp-server.json";
static const char* ENV_FILE = "/etc/amp-server.env";

/** Is a device of the settings ("usbaud 1-1.2", "usbser 1-1.1") plugged in? */
static void checkDevice(const string& device, const char* what, const char* key, NodeCheck::Section& out) {
    if (device.empty())
        return;
    static Log quiet([](const char*, const char*, const char*) { });
    string dev;
    int card, rc = -1;
    if (device.starts_with("usbser "))
        rc = resolveUSBSerialDevice(device.substr(7).c_str(), dev);
    else if (device.starts_with("usbaud "))
        rc = strcmp(key, "aslAudioDevice") == 0 ? resolveUSBSoundDevice(device.substr(7).c_str(), card, dev) :
            resolveUSBHIDDevice(quiet, device.substr(7).c_str(), dev);
    if (rc < 0)
        out.add("config.device_missing", Level::ERROR, string(what) + " (" + device + ") isn't there", 
            "Is it plugged into the same USB port as before? Choose it again on the configuration page if not.",
            { { "device", device } });
    else
        out.add("config.device", Level::OK, string(what) + " (" + device + ") is there", "", { { "device", device } });
}

NodeCheck::Setup nodeCheckSetup(const string& given, const char* version, bool inProgram) {

    NodeCheck::Setup s;
    s.program = "amp-server";
    s.version = version;

    // The environment: the service's file, or our own
    map<string, string> env;
    struct stat st;
    if (!inProgram && stat(ENV_FILE, &st) == 0)
        NodeCheck::readEnvFile(ENV_FILE, env, s.config);
    else
        for (const char* n : { "AMP_CONTROL_SOCKET", "AMP_AMI_USERS_FILE", "AMP_LINKS_FILE", "AMP_LISTS_FILE", 
            "AMP_PARROT_SUMMARY_FILE" })
            if (const char* v = getenv(n); v && *v)
                env[n] = v;
    NodeCheck::checkJsonFiles(env, s.config);
    if (!inProgram)
        s.controlSocket = env.contains("AMP_CONTROL_SOCKET") && !env["AMP_CONTROL_SOCKET"].empty() ? 
            env["AMP_CONTROL_SOCKET"] : "/run/amp-server/control.sock";

    string file = given;
    if (file.empty()) {
        // (without the rights to look into the folder it isn't missing)
        errno = 0;
        file = stat(SERVICE_FILE, &st) == 0 || errno == EACCES ? SERVICE_FILE : 
            string(getenv("HOME") ? getenv("HOME") : "") + "/amp-server.json";
    }
    s.config.title = "Settings (" + file + ")";
    NodeCheck::Section fileCheck;
    NodeCheck::checkJsonFile("The configuration", file, true, fileCheck);
    json cfg;
    if (!fileCheck.has(Level::ERROR)) {
        ifstream in(file);
        cfg = json::parse(in, nullptr, false);
    }
    if (!cfg.is_object()) {
        for (const auto& f : fileCheck.findings)
            s.config.findings.push_back(f);
        s.stop = true;
        return s;
    }

    auto str = [&cfg](const char* k, const string& def = "") {
        return !cfg.contains(k) ? def : cfg[k].is_string() ? cfg[k].get<string>() : 
            cfg[k].is_number_integer() ? to_string(cfg[k].get<long>()) : def; };
    const string port = str("iaxPort", "4569");
    s.iaxPort = port.find_first_not_of("0123456789") == string::npos && port.size() < 6 ? (unsigned)atoi(port.c_str()) : 0;
    s.regUrl = str("aslRegUrl", "https://register.allstarlink.org");
    if (str("loginMode") == "app") {
        s.config.add("config.app_login", Level::INFO, "This connects as an app: it has no node number, isn't registered, "
            "and nobody can call it");
        if (str("appCallsign").empty() || str("appPassword").empty())
            s.config.add("config.app_login", Level::ERROR, "The AllStarLink call sign or password of the app login is missing");
    }
    else {
        if (!str("node").empty())
            s.nodes.push_back({ str("node"), str("password"), !str("aslStatUrl", "x").empty() });
        // (without one there is still the rest to look at)
        NodeCheck::checkNodes(s);
        s.stop = false;
    }
    if (str("callsign").empty() && str("loginMode") != "app")
        s.config.add("config.callsign", Level::WARNING, "There is no call sign in the settings");

    const string audio = str("aslAudioDevice");
    if (audio.empty())
        s.config.add("config.no_audio_device", Level::WARNING, "No sound card is chosen, so there is no radio");
    else {
        checkDevice(audio, "The sound card", "aslAudioDevice", s.config);
        if (str("aslCosDevice").empty())
            s.config.add("config.no_cos", Level::WARNING, "No carrier detect device is chosen, so nothing is ever received from the radio");
        checkDevice(str("aslCosDevice"), "The carrier detect device", "aslCosDevice", s.config);
        checkDevice(str("aslPttDevice"), "The PTT device", "aslPttDevice", s.config);
    }
    return s;
}

    }
}
