// session.h — THE ONE VERDICT CHANNEL from a SESSION FIXTURE (TEST-COST-1 B2): an engine fixture that runs several proofs on
// ONE engine boot prints each one's verdict on the lines tests/support/session.sh prints for a shell session (no second
// format; scripts/gate_runlog.py records one verdict per declared name - jah_gpu_row(<row> ... VERDICTS <v>...)):
//   ARM-BEGIN <row>.<v>
//   ARM <row>.<v> PASS|FAIL <ms>                 <ms>: the verdict's own span by the steady clock (its price, call 9)
//   ARM <row>.<v> NOTRUN 0 behind <row>.<u>      v needs u's product and u did not pass
// The fixture runs through tests/support/session_run.py, which restarts it after a verdict that crashed or timed out, the
// verdicts that passed before handed over in JAH_SESSION_PASSED (read here: a dependant of a passed verdict still runs).
#pragma once

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <sstream>
#include <map>
#include <string>
#include <utility>

namespace enginetest {

class Session {
public:
    explicit Session(std::string row) : row_(std::move(row))
    {
        std::istringstream passed(std::getenv("JAH_SESSION_PASSED") ? std::getenv("JAH_SESSION_PASSED") : "");
        for (std::string v; std::getline(passed, v, ',');)
            if (!v.empty()) before_[v] = Pass;
    }
    /// true when every verdict in `needs` passed; else prints v NOTRUN behind the first that did not (and returns false)
    bool needs(const std::string &v, std::initializer_list<const char *> needs)
    {
        for (const char *u : needs) {
            const auto it = verdict_.find(u);
            const bool ok = it != verdict_.end() ? it->second == Pass : before_.count(u) != 0;
            if (!ok) {
                verdict_[v] = NotRun;
                std::printf("ARM %s.%s NOTRUN 0 behind %s.%s\n", row_.c_str(), v.c_str(), row_.c_str(), u);
                std::fflush(stdout);
                return false;
            }
        }
        return true;
    }
    void begin(const std::string &v)
    {
        std::printf("ARM-BEGIN %s.%s\n", row_.c_str(), v.c_str());
        std::fflush(stdout);
        t0_ = std::chrono::steady_clock::now();
    }
    void end(const std::string &v, bool pass)
    {
        const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0_).count();
        verdict_[v] = pass ? Pass : Fail;
        std::printf("ARM %s.%s %s %lld\n", row_.c_str(), v.c_str(), pass ? "PASS" : "FAIL", ms);
        std::fflush(stdout);
    }
    /// the session's exit code: 0 when every verdict it reached passed (a declared verdict it never reached is the run
    /// log's NOTRUN - never green)
    int exitCode() const
    {
        for (const auto &kv : verdict_) if (kv.second != Pass) return 1;
        return verdict_.empty() ? 1 : 0;
    }

private:
    enum V { Pass, Fail, NotRun };
    std::string row_;
    std::map<std::string, V> verdict_, before_;   // (before_: the verdicts a previous process of the session passed)
    std::chrono::steady_clock::time_point t0_;
};

}   // namespace enginetest
