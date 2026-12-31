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
 *
 *
 * This file provides the main entry point for the AMP Server. All of the 
 * major components are instantiated and hooked together in this file so
 * it should be a good place to start to navigate the rest of the application.
 */
#include <execinfo.h>
#include <signal.h>
#include <syslog.h>
#include <iostream>
#include <ctime>
#include <map>
#include <fstream>

// 3rd party HTTP/HTTPS client
#include <curl/curl.h>
// 3rd party command-line parser
#include <argparse/argparse.hpp>

// Non-AMP stuff from my C++ tools library
#include "kc1fsz-tools/Log.h"
#include "kc1fsz-tools/linux/StdClock2.h"
#include "kc1fsz-tools/MTLog3.h"
#include "kc1fsz-tools/threadsafequeue2.h"
#include "kc1fsz-tools/CircularBuffer2.h"
#include "kc1fsz-tools/CircularBuffer2Locked.h"

// All of this comes from AMP Core
#include "TraceLog.h"
#include "amp/Preload.h"
#include "EventLoop.h"
#include "Transcoder_Opus.h"
#include "ThreadUtil.h"
#include "service-thread.h"
#include "MultiRouter.h"
#include "LineIAX2.h"
#include "AppAuthValidatorCurl.h"
#include "AppTokenSourceCurl.h"
#include "LineUsb.h"
#include "LineSDRC.h"
#include "Bridge.h"
#include "NodeControl.h"
#include "NodeCheck.h"
#include "node-check.h"
#include "StatsCounters.h"
#ifdef AMP_ICECAST
#include "StreamService.h"
#endif
#include "BridgeCall.h"
#include "WebUi.h"
#include "AudioProcessing.h"
#include "ConfigPoller.h"
#include "SignalIn.h"
#include "SignalOut.h"
#include "TimerTask.h"
#include "QueueConsumer.h"
#include "NodeDatabase.h"
#include "TTSServiceSimple.h"
#include "SpeechService.h"

// And a few things from AMP Server
#include "LocalRegistryStd.h"
#include "LocalAuthenticatorStd.h"
#include "config-handler.h"
#include "EchoLinkDirectory.h"
#include "LineEchoLink.h"
#include "LineLocalLink.h"
#include "NodeLists.h"
#include "NodeDirectory.h"
#include "LinksFile.h"
#include "HubActions.h"
#include "BridgeNodeActions.h"
#include "AmiServer.h"
#include "NodeCommands.h"

#define MAX_CALLS (8)
// EchoLink's own node: the link to the radio's node and the stations
#define EL_MAX_CALLS (16)
#define LINE_ID_BRIDGE_EL (11)
#define LINE_ID_ECHOLINK (21)
#define LINE_ID_LOCAL_LINK (23)
// (where EchoLink's node sends its link reports: nobody reports them)
#define LINE_ID_NOWHERE (98)

using namespace std;
using namespace kc1fsz;

// ### TODO: FIGURE OUT HOW TO MAKE THIS AUTOMATIC
// A release build is given its version (cmake -DAMP_RELEASE_VERSION=...)
#ifdef AMP_RELEASE_VERSION
static const char* VERSION = AMP_RELEASE_VERSION;
#else
static const char* VERSION = "20260626.0";
#endif
static const char* const GIT_HASH = "?";
static const char* PUBLIC_USER = "radio";

// Line IDs
#define LINE_ID_IAX (1)
#define LINE_ID_STATS (12)
#define LINE_ID_SIGNAL_OUT (31)
#define LINE_ID_BRIDGE (10)
#define LINE_ID_TTS_SIMPLE (19)
#define LINE_ID_SPEECH (20)

static void sigHandler(int sig);
static void stopHandler(int sig);
// (for stopHandler())
static LineUsb* stopRadio = nullptr;
// What was there before it: the control socket's, which removes its file
static void (*stopNext[2])(int) = { SIG_DFL, SIG_DFL };

// These are potentially large structure, so keeping it off the stack
static amp::BridgeCall callBank[MAX_CALLS];
static amp::BridgeCall elCallBank[EL_MAX_CALLS];
// What is reported to the ASL stats server and to local scripts (amp-rx). Shared 
// with the service thread.
static amp::StatsCounters statsCounters;
static LineIAX2::Call iaxCallBank[MAX_CALLS];
// Space for holding a bit of log history to drive the log display on the web UI
static char logBufferSpace[80 * 2048];

#ifdef AMP_ICECAST
/**
 * The Icecast settings are in the configuration file as icecast<n><Setting>
 * (ex: icecast1Host, icecast1Password, icecast2Rate). They are the same as the
 * AMP_ICECAST_<n>_<SETTING> environment variables of the other programs, which 
 * are used for anything that isn't in the file.
 */
static std::map<std::string, std::string> icecastSettings(const json& cfg) {
    static const char* NAMES[] = { "HOST", "PORT", "MOUNT", "USER", "PASSWORD", "PROTOCOL", 
        "TLS", "RATE", "CHANNELS", "BITRATE", "NAME", "DESCRIPTION", "GENRE", "URL", "PUBLIC" };
    std::map<std::string, std::string> result;
    for (unsigned n = 1; n <= amp::StreamService::MAX_STREAMS; n++) {
        for (const char* name : NAMES) {
            std::string env = "AMP_ICECAST_" + std::to_string(n) + "_" + name;
            // icecast1Host: first letter up, the rest down
            std::string key = "icecast" + std::to_string(n) + name;
            for (unsigned i = 9; i < key.length(); i++)
                key[i] = tolower(key[i]);
            if (cfg.contains(key)) {
                const json& v = cfg[key];
                if (v.is_string())
                    result[env] = v.get<std::string>();
                else if (v.is_number_integer())
                    result[env] = std::to_string(v.get<long long>());
                else if (v.is_boolean())
                    result[env] = v.get<bool>() ? "ON" : "OFF";
            }
            else if (getenv(env.c_str()) != 0) {
                result[env] = getenv(env.c_str());
            }
        }
    }
    return result;
}
#endif

int main(int argc, const char** argv) {

    // "amp-server --check": looks for problems, and ends
    if (const int rc = amp::NodeCheck::commandLine(argc, argv, "config", [](const string& file) {
        return amp::nodeCheckSetup(file, VERSION, false); }); rc >= 0)
        return rc;

    // Name the thread
    amp::setThreadName("amp-server");
    // Install the crash stack handler
    signal(SIGSEGV, sigHandler);

    // Open a connection to the system logger
    // LOG_PID includes the process ID in each entry
    // LOG_CONS It instructs the program to write log messages directly to the 
    //   system console (/dev/console) as a fallback if it fails to send them to 
    //   the main syslog daemon.
    // LOG_USER identifies the facility (type of program)
    openlog("amp-server", LOG_PID | LOG_CONS, LOG_USER);

    // syslog startup stuff
    syslog(LOG_INFO,"AMP Server startup %s", VERSION);

    // This is where log messages are written so that they can be pulled 
    // later for display in the UI. Each entry in the log uses a LogEntry structure.
    CircularBuffer2 logBuffer(logBufferSpace, sizeof(logBufferSpace), sizeof(amp::LogEntry)); 
    CircularBuffer2Locked lockedLogBuffer(logBuffer);
    unsigned logSeq = 1;

    // Create a logger that holds onto some history for display purposes.
    MTLog3 log([&logBuffer, &logSeq](const char* sev, const char* dt, const char* msg) {
        // Certain messages are copied into syslog.
        if (sev[0] == 'E') {
            syslog(LOG_ERR, msg);
        }
        else if (sev[0] == '!') {
            syslog(LOG_NOTICE, msg);

        }
        // Write to standard out
        std::cout << sev << " " << dt << " " << msg << std::endl;

        // Write log line into the buffer so it is available for the web UI
        amp::LogEntry entry;
        entry.seq = logSeq++;
        snprintf(entry.text, sizeof(entry.text), "%s %s %s", sev, dt, msg);
        logBuffer.push(&entry, sizeof(amp::LogEntry));
    });

    log.info("AMP Server");
    log.info("Powered by the Ampersand ASL Project https://github.com/Ampersand-ASL");
    log.info("Copyright (C) 2026, Bruce MacKinnon KC1FSZ");
    log.info("Copyright (C) 2026, Patrick Perdue, N2DYI");
    log.info("Version %s Git Hash %s", VERSION, GIT_HASH);

    // Opus encoders: complexity (CPU) and bitrate, for every call
    {
        std::string err;
        if (!kc1fsz::Transcoder_Opus::configureFromEnv(err))
            log.error("%s (Opus keeps complexity %d, %d bps)", err.c_str(),
                kc1fsz::Transcoder_Opus::getDefaultComplexity(), kc1fsz::Transcoder_Opus::getDefaultBitrate());
        else
            log.info("Opus encoding: complexity %d, %d bps", kc1fsz::Transcoder_Opus::getDefaultComplexity(),
                kc1fsz::Transcoder_Opus::getDefaultBitrate());
    }
    log.info("----------------------------------------------------------------------");

    // Diagnostic
    timespec t1;
    clock_getres(CLOCK_MONOTONIC, &t1);
    log.info("Clock resolution %lu ns", (unsigned long)t1.tv_nsec);

    // This is a monotonic clock that won't be impacted by time shifts/NFT. However, 
    // it can't be used to produce displayable clock times because the epoch is relative
    // to boot time.
    StdClock2 clock;

    // A special log used for tracing/performance analysis
    const unsigned traceLogDataLen = 1024;
    std::string traceLogData[traceLogDataLen];
    TraceLog traceLog(clock, traceLogData, traceLogDataLen);

    // Get libcurl going
    CURLcode res = curl_global_init(CURL_GLOBAL_ALL);
    if (res) {
        log.error("Libcurl failed to initialize %d", res);
        std::exit(-1);
    }

    // Parse command line arguments
    argparse::ArgumentParser program("amp-server", VERSION);
    string cfgFileName;
    string defaultCfgFileName = getenv("HOME");
    defaultCfgFileName += "/amp-server.json";
    program.add_argument("--config")
        .help("Name of configuration file")
        .default_value(defaultCfgFileName)
        .store_into(cfgFileName);
    
    int uiPort = 8080;
    program.add_argument("--httpport")
        .store_into(uiPort)
        .default_value(8080)
        .help("Port number for HTTP UI server");

    string uiPwd;
    program.add_argument("--httppwd")
        .help("Password for HTTP UI/API authentication")
        .store_into(uiPwd);

    program.add_argument("--trace")
        .help("Turn on network tracing")
        .default_value(false)
        .implicit_value(true);

    program.add_argument("--capture")
        .help("Turn on network capture")
        .default_value(false)
        .implicit_value(true);

    int iaxPort = 0;
    program.add_argument("--iaxport")
        .store_into(iaxPort)
        .default_value(0)
        .help("IAX port, overrides system configuration");

    string callNode;
    string controlSocket;
    program.add_argument("--controlsocket")
        .help("Socket for local scripts (amp-server-rx), default /run/amp-server/control.sock, "
            "or AMP_CONTROL_SOCKET. OFF turns it off")
        .store_into(controlSocket);

    program.add_argument("--callnode")
        .help("Node to call immediately")
        .store_into(callNode);

    // (done before this, see NodeCheck::commandLine())
    program.add_argument("--check")
        .help("Look for problems (settings, registration, address, can it be called) and end. "
            "With --json, or --node and a number")
        .default_value(false)
        .implicit_value(true);

    try {
        program.parse_args(argc, argv);
    } catch (const std::exception& err) {
        log.error("Argument error: %s", err.what());
        std::exit(-2);
    }

    log.info("Using configuration file %s", cfgFileName.c_str());

    // Create a default/starting config file if this is the first time.
    if (!filesystem::exists(cfgFileName)) {
        log.info("Creating default configuration");
        ofstream cfg(cfgFileName);
        if (cfg.is_open()) 
            cfg << "{}" << endl;
        else {
            log.error("Unable to create default configuration");
            std::exit(-3);
        }
    }

    // This installation's client ID for AllStarLink App Authentication (app login):
    // made once and kept in the configuration
    {
        json c = json::object();
        try {
            ifstream in(cfgFileName);
            c = json::parse(in);
        } catch (std::exception&) {
        }
        if (c.is_object() && !(c.contains("appClientId") && c["appClientId"].is_string() &&
            AppTokenSourceCurl::validClientId(c["appClientId"].get<std::string>()))) {
            c["appClientId"] = AppTokenSourceCurl::newClientId();
            ofstream out(cfgFileName);
            if (out.is_open())
                out << c.dump(4, ' ', false, nlohmann::json::error_handler_t::replace) << endl;
            else
                log.error("Unable to save the app client ID");
        }
    }

    // A queue used by other threads to pass messages into the main thread's
    // router.
    threadsafequeue2<MessageCarrier> respQueue;
    // A wrapper that makes the response queue look like a MessageConsumer.
    // We would use this **outside of the main thread** to put things onto the 
    // respQueue declared above.
    QueueConsumer respQueueConsumer(respQueue);

    // This is the router (aka "bus") that passes Message objects between the rest 
    // of the components in the system. You'll see that everything else below is
    // wired to the router one way or the other.
    MultiRouter router(respQueue);

    // Setup a way to pass messages over to the service thread
    threadsafequeue2<MessageCarrier> serviceThreadReqQueue;
    QueueConsumer serviceThreadReqQueueConsumer(serviceThreadReqQueue);
    // Pass message from local router up to the service thread
    router.addRoute(&serviceThreadReqQueueConsumer, LINE_ID_STATS);

    // Get the service thread running. This handles non-time-sensitive
    // stuff like registration, stats, etc.
    std::thread serviceThread(amp::serviceThread, &cfgFileName, &log, VERSION, 
        &statsCounters, &serviceThreadReqQueue);

    // The Bridge is what provides the audio conference capability. The various 
    // Lines connect to the Bridge.
    amp::Bridge bridge10(log, traceLog, clock, router, amp::BridgeCall::Mode::NORMAL, 10, 
        LINE_ID_SPEECH, 0, 0, 1, LINE_ID_STATS, LINE_ID_TTS_SIMPLE, callBank, MAX_CALLS);
    router.addRoute(&bridge10, 10);
    bridge10.setStats(&statsCounters);

    // The delay of what comes in from the network, which gives late frames time to get here
    const char* jitterMin = getenv("AMP_JITTER_MIN_MS");
    const char* jitterMax = getenv("AMP_JITTER_MAX_MS");
    const int jitterMinMs = std::clamp(jitterMin && *jitterMin ? atoi(jitterMin) : 40, 20, 500);
    const int jitterMaxMs = std::clamp(jitterMax && *jitterMax ? atoi(jitterMax) : 200, jitterMinMs, 500);
    bridge10.setJitterBuffer(jitterMinMs, jitterMaxMs);
    log.info("Jitter buffer %d to %d ms", jitterMinMs, jitterMaxMs);

    // What the parrot (*76) says after a recording, and how long it waits before it 
    // speaks (parrotSummaryFile and parrotSpeakDelayMs in the configuration file, or
    // AMP_PARROT_SUMMARY_FILE and AMP_PARROT_SPEAK_DELAY_MS). The summary file is read 
    // again when it changes.
    {
        json parrotCfg = json::object();
        try {
            ifstream cf(cfgFileName);
            parrotCfg = json::parse(cf);
        } catch (std::exception& ex) {
            log.error("Unable to read the parrot settings: %s", ex.what());
        }
        std::string file = getenv("AMP_PARROT_SUMMARY_FILE") ? getenv("AMP_PARROT_SUMMARY_FILE") : "";
        if (parrotCfg.contains("parrotSummaryFile") && parrotCfg["parrotSummaryFile"].is_string())
            file = parrotCfg["parrotSummaryFile"].get<std::string>();
        bridge10.setParrotSummaryFile(file.c_str());
        int delayMs = getenv("AMP_PARROT_SPEAK_DELAY_MS") ? atoi(getenv("AMP_PARROT_SPEAK_DELAY_MS")) : -1;
        if (parrotCfg.contains("parrotSpeakDelayMs")) {
            const json& d = parrotCfg["parrotSpeakDelayMs"];
            delayMs = d.is_string() ? atoi(d.get<std::string>().c_str()) : 
                d.is_number_integer() ? d.get<int>() : delayMs;
        }
        if (delayMs >= 0) {
            bridge10.setParrotSpeakDelayMs((unsigned)delayMs);
            log.info("Parrot waits %d ms before it speaks", delayMs);
        }
        // Archive of the audio that callers send to the parrot (off unless "parrotArchive" 
        // is "ON", or AMP_PARROT_ARCHIVE=ON)
        std::string archive = getenv("AMP_PARROT_ARCHIVE") ? getenv("AMP_PARROT_ARCHIVE") : "";
        if (parrotCfg.contains("parrotArchive") && parrotCfg["parrotArchive"].is_string())
            archive = parrotCfg["parrotArchive"].get<std::string>();
        if (archive == "ON") {
            std::string dir = getenv("AMP_PARROT_ARCHIVE_DIR") ? getenv("AMP_PARROT_ARCHIVE_DIR") : "";
            if (parrotCfg.contains("parrotArchiveDir") && parrotCfg["parrotArchiveDir"].is_string())
                dir = parrotCfg["parrotArchiveDir"].get<std::string>();
            bridge10.setParrotArchive(dir.empty() ? "/var/lib/amp-server/archive" : dir.c_str());
        }
    }

    // Icecast streams of the audio of the node (icecast<n>... in the configuration
    // file). They are set up when the server starts, so changes to them need a 
    // restart.
#ifdef AMP_ICECAST
    amp::StreamService streams(log);
    {
        json streamCfg = json::object();
        try {
            ifstream cf(cfgFileName);
            streamCfg = json::parse(cf);
        } catch (std::exception& ex) {
            log.error("Unable to read the Icecast settings: %s", ex.what());
        }
        const auto settings = icecastSettings(streamCfg);
        std::vector<std::string> errors;
        auto configs = amp::StreamService::parseConfig(
            [&settings](const char* name) -> const char* { 
                auto it = settings.find(name); 
                return it == settings.end() ? nullptr : it->second.c_str(); 
            }, "Ampersand Server", errors);
        for (const auto& e : errors)
            log.error("%s", e.c_str());
        if (streams.configure(configs) > 0)
            bridge10.setTap(streams.tap());
    }
#endif

    // Who may connect (ASL3's allowlist/denylist, "database put denylist/<node> ..."):
    // the node's lists are for IAX callers; EchoLink's node has lists of its own
    // ("database put denylist/<EchoLink's node> ...")
    amp::NodeLists lists, elLists;
    {
        const char* f = getenv("AMP_LISTS_FILE");
        string err;
        if (!lists.load(f && f[0] ? f : "/var/lib/amp-server/lists.json", err))
            log.error("Lists not loaded: %s", err.c_str());
        bridge10.setLists(&lists);
    }

    // EchoLink: stations are calls into a node of their own ("echolinkNode"), which
    // is always linked to the radio's node. The settings are in the configuration
    // (the EchoLink section of the web page); the node needs a restart to change.
    json elCfg = json::object();
    try {
        ifstream cf(cfgFileName);
        elCfg = json::parse(cf);
    } catch (std::exception& ex) {
    }
    auto cfgStr = [](const json& c, const char* k, const char* d = "") {
        // (a field left empty on the page is the default too)
        if (c.contains(k) && c[k].is_string() && !c[k].get<std::string>().empty()) 
            return c[k].get<std::string>();
        if (c.contains(k) && c[k].is_number_integer()) return std::to_string(c[k].get<int>());
        return std::string(d);
    };
    // (the number is only used inside this program and in its lists, so there is no need
    // to pick one, but it can't be the radio node's)
    auto elNodeOf = [&cfgStr](const json& c) {
        const string n = cfgStr(c, "echolinkNode", "1999");
        return n == "1999" && cfgStr(c, "node") == n ? string("1998") : n;
    };
    const string elNode = cfgStr(elCfg, "echolinkEnable") == "ON" ? elNodeOf(elCfg) : "";
    const string radioNode = cfgStr(elCfg, "node");
    amp::Bridge bridgeEL(log, traceLog, clock, router, amp::BridgeCall::Mode::NORMAL, LINE_ID_BRIDGE_EL,
        0, 0, 0, 1, LINE_ID_NOWHERE, 0, elCallBank, EL_MAX_CALLS);
    amp::StatsCounters elStats;
    amp::EchoLinkDirectory echoDir(log);
    amp::LineEchoLink echoLine(log, clock, LINE_ID_ECHOLINK, router, LINE_ID_BRIDGE_EL, echoDir, &elLists);
    amp::LineLocalLink localLink(log, clock, LINE_ID_LOCAL_LINK, router, LINE_ID_BRIDGE, radioNode,
        LINE_ID_BRIDGE_EL, elNode.empty() ? "0" : elNode);
    bool echoOn = false;
    string echoApplied;
    // (applied at the start and when the configuration changes)
    auto applyEchoLink = [&](const json& c) {
        if (elNode.empty())
            return;
        const string envServers = getenv("AMP_ECHOLINK_SERVERS") ? getenv("AMP_ECHOLINK_SERVERS") : "";
        const string servers = !envServers.empty() ? envServers : cfgStr(c, "echolinkServers",
            "naeast.echolink.org,nasouth.echolink.org,servers.echolink.org,backup.echolink.org");
        amp::LineEchoLink::Config lc;
        lc.call = cfgStr(c, "echolinkCall");
        lc.name = "Ampersand";
        lc.node = elNode;
        lc.info = cfgStr(c, "echolinkInfo");
        lc.maxStations = (unsigned)std::max(1, std::min(EL_MAX_CALLS - 1, atoi(cfgStr(c, "echolinkMax", "5").c_str())));
        lc.bindAddr = getenv("AMP_ECHOLINK_BIND") ? getenv("AMP_ECHOLINK_BIND") : "";
        lc.audioPort = atoi(cfgStr(c, "echolinkPort", "5198").c_str());
        const string password = cfgStr(c, "echolinkPassword");
        const string location = cfgStr(c, "echolinkLocation", "Ampersand node");
        const string key = lc.call + "|" + password + "|" + location + "|" + lc.info + "|" +
            to_string(lc.maxStations) + "|" + to_string(lc.audioPort) + "|" + servers;
        if (key == echoApplied)
            return;
        echoApplied = key;
        if (elNodeOf(c) != elNode || cfgStr(c, "echolinkEnable") != "ON")
            log.info("EchoLink: turning it on or off, or another node, takes a restart");
        if (lc.call.empty() || password.empty()) {
            log.error("EchoLink needs a call sign and a password: no EchoLink");
            return;
        }
        vector<string> list;
        {
            string t;
            for (char ch : servers + ",") {
                if (ch == ',' || ch == ' ') { if (!t.empty()) list.push_back(t); t.clear(); }
                else t += ch;
            }
        }
        echoDir.stop();
        echoDir.configure(lc.call, password, location, list,
            getenv("AMP_ECHOLINK_DIR_PORT") ? atoi(getenv("AMP_ECHOLINK_DIR_PORT")) : 5200, 600);
        echoOn = echoLine.open(lc) == 0;
        if (echoOn)
            echoDir.start();
        else
            log.error("EchoLink not started (ports %d/%d in use?)", lc.audioPort, lc.audioPort + 1);
    };
    if (!elNode.empty()) {
        if (elNode == radioNode)
            log.error("EchoLink's node (echolinkNode) must be another number than the node");
        router.addRoute(&bridgeEL, LINE_ID_BRIDGE_EL);
        router.addRoute(&echoLine, LINE_ID_ECHOLINK);
        router.addRoute(&localLink, LINE_ID_LOCAL_LINK);
        bridgeEL.setLocalNodeNumber(elNode.c_str());
        bridgeEL.setStats(&elStats);
        elStats.setNodeNumber(elNode);
        {
            const char* f = getenv("AMP_ECHOLINK_LISTS_FILE");
            string err;
            if (!elLists.load(f && f[0] ? f : "/var/lib/amp-server/echolink-lists.json", err))
                log.error("EchoLink's lists not loaded: %s", err.c_str());
            // (read again when the file changes)
            bridgeEL.setLists(&elLists);
            log.info("EchoLink's node %s: %u allowed, %u denied", elNode.c_str(),
                (unsigned)elLists.get("allowlist").size(), (unsigned)elLists.get("denylist").size());
        }
        bridgeEL.setEchoLinkLine(LINE_ID_ECHOLINK);
        // (*3 and an EchoLink number on the radio: the station joins EchoLink's node)
        bridge10.setEchoLinkLine(LINE_ID_ECHOLINK);
        bridgeEL.setJitterBuffer(jitterMinMs, jitterMaxMs);
        applyEchoLink(elCfg);
        localLink.start();
    }

    // The socket that scripts use to ask this node questions (amp-server-rx). The
    // node number comes from the configuration.
    amp::NodeControl control(log, "", statsCounters);
    control.setLists(&lists);
    control.setVersion(string("Ampersand amp-server ") + VERSION);
    // EchoLink's node has commands of its own (its lists, its stats); a command
    // goes to the node it names
    const bool socketAllows = amp::NodeControl::modeAllowsChanges(amp::NodeControl::modeFromEnv(log));
    amp::NodeCommands elCommands(elNode, elStats, time(nullptr));
    amp::NodeDirectory directory;
    // The radio's node: its number is the configuration's (it follows a change)
    directory.add("", &control.commands(), &statsCounters);

    // Links (ilink and *1/*2/*3 from the control socket and AMI): done on the
    // main thread. Permanent links are kept in a file, dialed when this starts
    // and again whenever they drop.
    amp::HubActions linkActions;
    bridge10.setActions(&linkActions);
    amp::LinksFile links;
    {
        const string file = getenv("AMP_LINKS_FILE") && getenv("AMP_LINKS_FILE")[0] ?
            getenv("AMP_LINKS_FILE") : "/var/lib/amp-server/links.json";
        string err;
        if (!links.load(file, err))
            log.error("Links file not loaded: %s", err.c_str());
        else if (!links.all().empty())
            log.info("%u permanent link(s) from %s", (unsigned)links.all().size(), file.c_str());
        bridge10.setLinks(&links);
    }

    // AllStarLink's list of nodes (fetched once a day), so that *3 and a node number is 
    // dialed with its last digit
    amp::NodeDatabase nodeList(log);
    {
        const char* file = getenv("AMP_ASTDB_FILE");
        const char* url = getenv("AMP_ASTDB_URL");
        nodeList.start(file && file[0] ? string(file) : string("/var/lib/amp-server/astdb.txt"), 
            url ? (strcmp(url, "OFF") == 0 ? "" : url) : "https://allmondb.allstarlink.org/");
        bridge10.setDialList(&nodeList);
    }
    amp::BridgeNodeActions nodeActions(bridge10, linkActions);
    control.setActions(&nodeActions);

    if (!elNode.empty()) {
        elCommands.setLists(&elLists, socketAllows);
        const string help =
            "echolink [status]               EchoLink: the directory, who is connected\n"
            "echolink find <number|call>     Look a station up in the directory\n"
            "echolink connect <number|call>  Connect to a station\n"
            "echolink drop <number|call>     Drop a station\n"
            "echolink chat <text>            Send text to the stations\n";
        auto ext = [&echoLine](const vector<string>& w, bool canChange) { return echoLine.command(w, canChange); };
        control.commands().addExtension("echolink", help, ext);
        elCommands.addExtension("echolink", help, ext);
        directory.add(elNode, &elCommands, &elStats);
    }
    control.setDispatcher([&directory](const string& line) { return directory.execute(line); });
    control.startFromEnv("/run/amp-server/control.sock", controlSocket);

    // The Asterisk Manager Interface (allmon3, AllScan, Supermon...), the same as
    // amp-hub's: off unless there is a file of users
    std::unique_ptr<amp::AmiServer> ami;
    if (getenv("AMP_AMI_USERS_FILE") != 0 && getenv("AMP_AMI_USERS_FILE")[0] != 0) {
        ami = std::make_unique<amp::AmiServer>(log, directory);
        const std::string bind = getenv("AMP_AMI_BIND") != 0 && getenv("AMP_AMI_BIND")[0] != 0 ?
            getenv("AMP_AMI_BIND") : "127.0.0.1:5038";
        std::string err;
        if (!ami->loadUsers(getenv("AMP_AMI_USERS_FILE"), err) || !ami->start(bind, err)) {
            log.error("AMI not started: %s", err.c_str());
            ami.reset();
        } else
            log.info("AMI on %s", bind.c_str());
    }

    // This is the Line that connects to the USB sound interface
    LineUsb radio2(log, clock, router, 2, 1, LINE_ID_BRIDGE, Message::UNKNOWN_CALL_ID, 
        LINE_ID_SIGNAL_OUT, LINE_ID_IAX);
    router.addRoute(&radio2, 2);
    // When the program is stopped in the middle of a transmission, the sound card must not go on 
    // playing the microphone
    stopRadio = &radio2;
    stopNext[0] = signal(SIGTERM, stopHandler);
    stopNext[1] = signal(SIGINT, stopHandler);
    // What the receiver (or microphone) hears is never sent on over -2 dBFS. This is a 
    // protection: there is no setting for it on purpose.
    radio2.setCaptureLimiter(-2.0f);
    // The audio processing: off until it is turned on
    amp::AudioProcessing audio(true);
    radio2.setAudio(&audio);
    bridge10.setRadioAudio(&audio);
    // Less delay: the audio tick right after each block from the sound card, and the 
    // sound card kept playing, so that it doesn't have to start for each transmission
    const char* tickAlign = getenv("AMP_TICK_ALIGN");
    radio2.setTickAlign(!(tickAlign && strcmp(tickAlign, "OFF") == 0));
    const char* playDelay = getenv("AMP_PLAY_DELAY_MS");
    int playDelayMs = playDelay && *playDelay ? atoi(playDelay) : 25;
    // (0: as it was, started for each transmission)
    if (playDelayMs != 0)
        playDelayMs = std::clamp(playDelayMs, 10, 100);
    radio2.setPlayDelayMs(playDelayMs);
    if (getenv("AMP_LOOP_STATS") && strcmp(getenv("AMP_LOOP_STATS"), "ON") == 0)
        EventLoop::setStatsLog(true);
    log.info("Sound card: play delay %d ms, tick lined up: %s", playDelayMs, 
        tickAlign && strcmp(tickAlign, "OFF") == 0 ? "no" : "yes");
    // Linked stations, for the courtesy tones: nodes and apps, and EchoLink stations 
    // (they are in a node of their own, which is always linked to this one)
    radio2.setLinkCounter([&bridge10, &bridgeEL]() {
        return bridge10.getCallCount(LINE_ID_IAX) + bridgeEL.getCallCount(LINE_ID_ECHOLINK);
    });
    radio2.setListenerCounter([&bridge10, &bridgeEL]() {
        return bridge10.getListenerCount(LINE_ID_IAX) + bridgeEL.getCallCount(LINE_ID_ECHOLINK);
    });

    // This manages the COS signal detect
    amp::SignalIn signalIn3(log, clock, router, 2, 
        Message::SignalType::COS_ON, Message::SignalType::COS_OFF);

    // This manages the PTT signal generation
    amp::SignalOut signalOut31(log, clock, router, 
        Message::SignalType::PTT_ON, Message::SignalType::PTT_OFF);
    router.addRoute(&signalOut31, LINE_ID_SIGNAL_OUT);

    // This manages the interface to the SDRC (if any)
    LineSDRC sdrcLine5(log, traceLog, clock, 5, 1, router, 10);
    router.addRoute(&sdrcLine5, 5);

    // This is the Line that makes the IAX2 network connection
    LocalRegistryStd locReg;
    LocalAuthenticatorStd locAuth(log);
    // Validates ASL App Authentication tokens (enabled by the "appAuth" setting)
    AppAuthValidatorCurl appAuthValidator(log);
    // Gets the tokens for calls made as an app (app login, the "loginMode" setting)
    AppTokenSourceCurl appTokenSource(log);
    LineIAX2 iax2Channel1(log, traceLog, clock, 1, router, 0, 0, &locReg, 
        &locAuth,
        10, PUBLIC_USER, iaxCallBank, MAX_CALLS);
    router.addRoute(&iax2Channel1, 1);
    // The allow/deny lists decide who may connect
    iax2Channel1.setAdmission([&lists](const string&, bool app, const string& who, string& why) {
        return lists.admits(app, who, why);
    });
    if (program["--trace"] == true)
        iax2Channel1.setTrace(true);
    if (program["--capture"] == true)
        iax2Channel1.setCapture(true);
    // (No pokes out to 61057 to keep a firewall hole open: that node is gone. Pokes
    // from others are still answered.)
    iax2Channel1.setDirectedPokeEnabled(true);

    // This is the HTTP server that provides the UI
    amp::WebUi webUi(log, clock, uiPort, 1, 2, 
        cfgFileName.c_str(), VERSION, traceLog);
    // This allow the WebUi to watch all traffic and pull out the things 
    // that are relevant for status display.
    router.addRoute(&webUi, MultiRouter::BROADCAST);   
    webUi.setUiPWd(uiPwd);
    // The permanent links on the page, and its Disconnect All (as ilink 6)
    webUi.setActions(&nodeActions);
    webUi.setAudio(&audio);
    webUi.setNodeCheck([cfgFileName]() {
        return amp::NodeCheck::toJson(amp::NodeCheck::run(amp::nodeCheckSetup(cfgFileName, VERSION, true))); });
    webUi.setSpeech(amp::SpeechService::engines, 
        [](const json& settings, const string& text, string& err) {
            // (one at a time: this is a small computer)
            static std::mutex one;
            std::lock_guard<std::mutex> lock(one);
            vector<int16_t> pcm;
            // (on the radio, what is wrong in it is only left out)
            const amp::SpeechService::Settings s = amp::SpeechService::parse(settings);
            if (s.engine == "dectalk" && settings.contains("speechInit") && settings["speechInit"].is_string() &&
                !(err = amp::SpeechService::checkInit(settings["speechInit"].get<string>())).empty())
                return string();
            if (!amp::SpeechService::speak(s, text, pcm, err))
                return string();
            return amp::SpeechService::wav48k(pcm);
        });

    // What the bridge has to say, by one of the speech engines (speechEnable)
    amp::SpeechService speech(log, respQueueConsumer);
    router.addRoute(&speech, LINE_ID_SPEECH);
    speech.start();

    // Get the UI thread going. 
    std::thread webUiThread(amp::WebUi::uiThread, &webUi, &respQueueConsumer,
        &lockedLogBuffer);
    // CircularBuffer2Locked lockedLogBuffer

    // This is a poller that watches for changes to the configuration file
    // and applies those changes to everything on the main thread.
    amp::ConfigPoller cfgPoller(log, cfgFileName.c_str(), 
        // This function will be called on any update to the configuration document.
        [&log, &webUi, &iax2Channel1, &appAuthValidator, &appTokenSource, &locReg, &locAuth, &radio2, 
        &signalIn3, &signalOut31, &bridge10, &sdrcLine5, &applyEchoLink, &speech,
         iaxPort]
        (const json& cfg) {

            log.info("Configuration change detected");
            // (not the passwords)
            {
                json shown = cfg;
                for (const char* k : { "password", "appPassword", "echolinkPassword" })
                    if (shown.contains(k) && shown[k].is_string() && !shown[k].get<std::string>().empty())
                        shown[k] = "(set)";
                cout << shown.dump() << endl;
            }

            // (the node number, or the call sign in app login mode)
            statsCounters.setNodeNumber(amp::WebUi::localIdentity(cfg));

            try {
                amp::configHandler(log, cfg, webUi, iax2Channel1, appAuthValidator, appTokenSource, 
                    locReg, locAuth, radio2, signalIn3, 
                    signalOut31, bridge10, sdrcLine5, iaxPort);
            }
            // ### TODO MORE SPECIFIC
            catch (json::exception& ex) {
                log.error("Failed to process configuration change %s", ex.what());
                return;
            }
            applyEchoLink(cfg);
            const amp::SpeechService::Settings s = amp::SpeechService::parse(cfg);
            speech.setSettings(s);
            using Names = amp::Bridge::RadioSpeech::Names;
            bridge10.setRadioSpeech({ .on = s.on, .all = s.all, .network = s.network, .hold = s.hold, .messages = s.messages,
                .duckDb = (float)s.duck, 
                .names = s.names == "both" ? Names::BOTH : s.names == "call" ? Names::CALL : Names::NODE });
        },
        // This function will be called once on startup
        [&log, &iax2Channel1, &callNode]
        (const json& cfgDoc) {
            const string localNode = amp::WebUi::localIdentity(cfgDoc);
            // If a node was specified on the command line then connect immediately
            if (!localNode.empty() && !callNode.empty()) {
                iax2Channel1.call(localNode.c_str(), callNode.c_str());
            }
        }
    );

    cfgPoller.setAudioCb([&webUi, &audio](const json& cfg) {
        webUi.setConfig(cfg);
        audio.apply(cfg);
    });

    // Setup a poller that looks at the bridge status and passes any updates
    // over to the web UI. We will get an event *AT LEAST* every 10 seconds.
    amp::BridgeStatusDocPoller statusPoller(log, clock, bridge10, 10 * 1000,
        [&webUi](const json& statusDoc) {
            webUi.setBridgeStatus(statusDoc);
        }
    );

    TTSServiceSimple ttsSimple19(log, clock, router, LINE_ID_TTS_SIMPLE,
        LINE_ID_BRIDGE);
    router.addRoute(&ttsSimple19, LINE_ID_TTS_SIMPLE);

    // Setup the EventLoop with all of the tasks that need to be run on this thread
    vector<Runnable2*> tasks = { &bridge10, &radio2, &iax2Channel1, &signalIn3, &signalOut31, &webUi, 
        &cfgPoller, &statusPoller, &ttsSimple19, &router };
    if (!elNode.empty()) {
        tasks.push_back(&bridgeEL);
        tasks.push_back(&echoLine);
        tasks.push_back(&localLink);
    }
    log.info("%lu KB of program loaded", amp::preloadProgram() / 1024);
    EventLoop::run(log, clock, 0, 0, tasks.data(), tasks.size(), nullptr, true);

    // #### TODO: At the moment there is no clean way to get out of the loop

    std::exit(0);
}

static void stopHandler(int sig) {
    stopRadio->muteSidetone();
    void (*next)(int) = stopNext[sig == SIGTERM ? 0 : 1];
    if (next != SIG_DFL && next != SIG_IGN && next != SIG_ERR)
        // (it ends the program)
        next(sig);
    signal(sig, SIG_DFL);
    raise(sig);
}

/** 
 * A crash signal handler that displays stack information on stdout
 */
static void sigHandler(int sig) {
    void *array[64];
    size_t size = backtrace(array, 64);
    fprintf(stderr, "=========================================================\n");
    fprintf(stderr, "IMPORTANT: Save this stack trace for analysis!\n\n");
    fprintf(stderr, "Error signal %d:\n", sig);
    fprintf(stderr, "Version %s Git Hash %s\n\n", VERSION, GIT_HASH);
    backtrace_symbols_fd(array, size, STDERR_FILENO);
    fprintf(stderr, "\naddr2line -r ./amp-server -fC <addr>\n\n");
    fprintf(stderr, "=========================================================\n");
    if (stopRadio)
        stopRadio->muteSidetone();
    // Now do the regular thing
    signal(sig, SIG_DFL); 
    raise(sig);
}
