// What the AutoEQ screen keeps and does, apart from how it looks: the
// catalogue of AutoEq, the measurement and the target chosen, and the
// correction played by the DDC effect.
#pragma once
#include "Correction.h"
#include <string>
#include <vector>

namespace app {
class Core;
}

namespace autoeq {

struct Headphone {
    std::string name, path, by; // path: its folder under "results"
};

// Addresses in the repository of AutoEq, on GitHub.
std::string indexAddress();
// A file of the folder of a headphone: its name plus `suffix`.
std::string fileAddress(const Headphone& headphone, const std::string& suffix);
std::string targetAddress(const std::string& target);
// The lines of the index: "- [Name](./source/type/Name) by source".
std::vector<Headphone> readIndex(const std::string& index);
// Targets of AutoEq offered by name.
const std::vector<std::string>& targets();

// The measurement in use; an empty curve when there is none.
void loadMeasured(Curve& measured);
// It came with the target AutoEq used for it.
bool hasOwnTarget();
// Keeps a measurement: a result file of AutoEq or a file of the user. False
// when no curve can be read from it.
bool setHeadphones(app::Core& core, const std::string& name, const std::string& by, const std::string& csv);
// For the headphones AutoEq publishes no measurement of, from the
// "GraphicEQ.txt" it worked out: what is kept is how far they are from their
// target, so no other target can be put against it.
bool setHeadphonesFromEqualization(app::Core& core, const std::string& name, const std::string& by, const std::string& graphic);

// The target chosen in "autoeq_target": "" the one of the measurement, "file"
// a file of the user, else one of targets().
enum class Target {
    Ready,
    Download, // get targetAddress() and give it to keepTarget()
    Missing,
};
Target loadTarget(app::Core& core, Curve& target);
bool keepTarget(const std::string& name, const std::string& csv);
bool haveTarget(const std::string& name);
// A CSV or TXT of the user as the target. False when no curve can be read from it.
bool setTargetFile(app::Core& core, const std::string& label, const std::string& text);

// The correction, played by the DDC effect from a file of its own.
bool applied(app::Core& core);
// Remembers what the effect had, to give it back in stop().
bool apply(app::Core& core, const std::string& vdc, std::string* error = nullptr);
// New contents for the file while it plays.
bool refresh(app::Core& core, const std::string& vdc, std::string* error = nullptr);
void stop(app::Core& core);
// The name a saved profile is offered with.
std::string profileName(app::Core& core);
// Into the DDC library, replacing one of the same name.
bool saveProfile(app::Core& core, const std::string& name, const std::string& vdc, std::string* error = nullptr);

} // namespace autoeq
