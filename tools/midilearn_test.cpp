#include "MidiLearn.h"
#include <cstdio>
using namespace shem;
int fails = 0;
#define CHECK(c, m) do { bool ok = (c); std::printf ("  [%s] %s\n", ok ? "PASS" : "FAIL", m); fails += ! ok; } while (0)
int main()
{
    MidiLearn ml; std::vector<MidiLearn::Change> ch; int p; float v;
    std::printf ("MIDI Learn\n");
    CHECK (! ml.handleCC (21, 64, p, v), "unmapped CC passes through");
    ml.setLearnMode (true); ml.startLearning (FLT_CUT);
    CHECK (ml.handleCC (21, 10, p, v), "CC swallowed while learning");
    ml.poll (ch);
    CHECK (ml.ccForParam (FLT_CUT) == 21 && ml.learningParam() < 0, "CC21 learned to Cutoff, learning finished");
    ch.clear();
    CHECK (ml.handleCC (21, 127, p, v) && p == FLT_CUT && v == 1.0f, "mapped CC drives Cutoff (norm 1.0)");
    ml.poll (ch);
    CHECK (ch.size() == 1 && ch[0].param == FLT_CUT, "message thread receives 1 change for host automation");
    ml.startLearning (FLT_RES); ml.handleCC (21, 0, p, v); ch.clear(); ml.poll (ch);
    CHECK (ml.ccForParam (FLT_RES) == 21 && ml.ccForParam (FLT_CUT) < 0, "re-learning CC21 moves it to Resonance");
    ml.startLearning (FLT_RES); ml.handleCC (22, 0, p, v); ch.clear(); ml.poll (ch);
    CHECK (ml.ccForParam (FLT_RES) == 22 && ! ml.handleCC (21, 5, p, v), "re-learning a parameter frees the old CC");
    ml.assign (74, MST_VOL);
    std::string s = ml.serialise();
    MidiLearn m2; m2.deserialise (s);
    CHECK (m2.ccForParam (FLT_RES) == 22 && m2.ccForParam (MST_VOL) == 74, ("state round-trip: " + s).c_str());
    m2.clearParam (MST_VOL);
    CHECK (m2.ccForParam (MST_VOL) < 0 && ! m2.handleCC (74, 1, p, v), "clear mapping");
    CHECK (! ml.handleCC (123, 0, p, v) && ! ml.handleCC (0, 1, p, v), "channel-mode / bank-select CCs are never learned");
    std::printf ("TOTAL FAILURES: %d\n", fails); return fails;
}
