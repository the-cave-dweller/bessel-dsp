#include "Codecs.h"
#include "Settings.h"
using namespace audio;
int main()
{
    Codecs a, b;
    a.device = Codecs::key("bluez_card.AA_BB_CC_DD_EE_01", false);
    b.device = Codecs::key("bluez_card.AA_BB_CC_DD_EE_02", false);
    a.readList(R"json([{"name":"ldac_sq","description":"LDAC (Standard Quality)"},{"name":"aptx_hd"},{"name":"aptx_hd"},{}])json");
    b.choices = a.choices;
    CodecPolicy p;
    if (a.choices.size() != 2 || !p.select(a,a.device,"aptx_hd") || !p.select(b,b.device,"ldac_sq")
        || p.select(a,b.device,"ldac_sq") || p.select(a,a.device,"sbc")) return 1;
    jdsp::Settings file;
    file.set("bluetooth_codecs", p.dump());
    CodecPolicy saved(jdsp::Settings::parse(file.serialize()).text("bluetooth_codecs"));
    if (saved.get(a.device) != "aptx_hd" || saved.get(b.device) != "ldac_sq"
        || !saved.get(Codecs::key("bluez_card.AA_BB_CC_DD_EE_01", true)).empty()) return 2;
    if (!saved.select(a,a.device,"") || !saved.get(a.device).empty() || saved.get(b.device).empty()) return 3;
    return 0;
}
