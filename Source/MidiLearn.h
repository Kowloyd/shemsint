// SHEMSINT – MIDI Learn (framework independent, lock-free between audio and message thread)
//
//  * one CC drives one parameter (re-learning a CC or a parameter replaces the old mapping)
//  * audio thread: handleCC() → returns true if the CC is mapped (it then no longer triggers
//    the engine's built-in CC function) and stores the value for the message thread
//  * message thread: poll() commits a pending learn and returns parameter changes to send to
//    the host with begin/endChangeGesture (so learned CCs record as normal automation)
#pragma once
#include "dsp/ParamDefs.h"
#include <atomic>
#include <array>
#include <string>
#include <vector>
#include <sstream>

namespace shem
{
class MidiLearn
{
public:
    MidiLearn()
    {
        for (auto& c : ccToParam) c.store (-1);
        for (auto& v : pendingValue) v.store (-1.0f);
        for (auto& p : paramToCC) p = -1;
    }

    // ---------------------------------------------------------------- message thread
    void startLearning (int paramIndex) { learnedCC.store (-1); learnTarget.store (paramIndex); }
    void stopLearning() { learnTarget.store (-1); }
    int  learningParam() const { return learnTarget.load(); }
    void setLearnMode (bool on) { learnMode.store (on); if (! on) stopLearning(); }
    bool isLearnMode() const { return learnMode.load(); }

    int ccForParam (int p) const { return (p >= 0 && p < NUM_PARAMS) ? paramToCC[(size_t) p] : -1; }

    void assign (int cc, int param)
    {
        if (cc < 0 || cc > 127 || param < 0 || param >= NUM_PARAMS) return;
        int oldParam = ccToParam[(size_t) cc].load();
        if (oldParam >= 0) paramToCC[(size_t) oldParam] = -1;
        int oldCC = paramToCC[(size_t) param];
        if (oldCC >= 0) ccToParam[(size_t) oldCC].store (-1);
        paramToCC[(size_t) param] = cc;
        ccToParam[(size_t) cc].store (param);
        ++revision;
    }
    void clearParam (int param)
    {
        if (param < 0 || param >= NUM_PARAMS) return;
        int cc = paramToCC[(size_t) param];
        if (cc >= 0) ccToParam[(size_t) cc].store (-1);
        paramToCC[(size_t) param] = -1;
        ++revision;
    }
    void clearAll() { for (int p = 0; p < NUM_PARAMS; ++p) clearParam (p); }

    struct Change { int param; float norm; };
    // Commit a learned CC; collect pending CC values. Returns true when the mapping changed.
    bool poll (std::vector<Change>& changes)
    {
        bool mapChanged = false;
        int cc = learnedCC.exchange (-1);
        int target = learnTarget.load();
        if (cc >= 0 && target >= 0)
        {
            assign (cc, target);
            learnTarget.store (-1);
            mapChanged = true;
        }
        for (int p = 0; p < NUM_PARAMS; ++p)
        {
            float v = pendingValue[(size_t) p].exchange (-1.0f);
            if (v >= 0.0f) changes.push_back ({ p, v });
        }
        return mapChanged;
    }

    // ---------------------------------------------------------------- audio thread
    // Returns true if the CC is consumed by a mapping (or by learning).  normOut = 0..1
    bool handleCC (int cc, int value, int& paramOut, float& normOut)
    {
        paramOut = -1;
        if (cc < 0 || cc > 119 || cc == 0 || cc == 32) return false;   // bank select / channel-mode msgs are never learned
        if (learnTarget.load() >= 0) { learnedCC.store (cc); }
        int p = ccToParam[(size_t) cc].load();
        if (p < 0) return learnTarget.load() >= 0;                     // while learning, swallow the CC
        normOut = (float) value / 127.0f;
        paramOut = p;
        pendingValue[(size_t) p].store (normOut);
        return true;
    }

    // ---------------------------------------------------------------- state
    std::string serialise() const
    {
        std::ostringstream os;
        for (int p = 0; p < NUM_PARAMS; ++p)
            if (paramToCC[(size_t) p] >= 0) os << paramToCC[(size_t) p] << ':' << paramDefs()[p].id << ';';
        return os.str();
    }
    void deserialise (const std::string& s)
    {
        clearAll();
        size_t pos = 0;
        while (pos < s.size())
        {
            size_t semi = s.find (';', pos); if (semi == std::string::npos) semi = s.size();
            std::string item = s.substr (pos, semi - pos);
            size_t colon = item.find (':');
            if (colon != std::string::npos)
            {
                int cc = std::atoi (item.substr (0, colon).c_str());
                std::string id = item.substr (colon + 1);
                for (int p = 0; p < NUM_PARAMS; ++p) if (id == paramDefs()[p].id) { assign (cc, p); break; }
            }
            pos = semi + 1;
        }
    }
    int getRevision() const { return revision; }

private:
    std::array<std::atomic<int>, 128> ccToParam;
    std::array<int, NUM_PARAMS> paramToCC;                 // message-thread copy for the GUI / state
    std::array<std::atomic<float>, NUM_PARAMS> pendingValue;
    std::atomic<int> learnTarget { -1 }, learnedCC { -1 };
    std::atomic<bool> learnMode { false };
    int revision = 0;
};
} // namespace shem
