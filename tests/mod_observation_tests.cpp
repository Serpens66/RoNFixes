#include "mods/runtime_observation.hpp"
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
}

int main() try {
    using namespace rf::mods;
    constexpr auto base = LR"(D:\Steam\steamapps\common\Rise of Nations)";
    constexpr auto local_file = LR"(d:\steam\STEAMAPPS\common\Rise of Nations\MODS\Test Pack\Data\rules.xml)";
    constexpr auto workshop_file = LR"(F:\Alt\steamapps\workshop\content\287450\1234\scenario\Scripts\test.bhs)";
    auto source = identify_observed_mod(base, local_file);
    require(source && source->origin == RF_MOD_ORIGIN_LOCAL && source->package == "Test Pack"
        && source->file == "Data/rules.xml", "Wrong local package or path");
    source = identify_observed_mod(base, workshop_file);
    require(source && source->origin == RF_MOD_ORIGIN_WORKSHOP && source->package == "1234"
        && source->file == "scenario/Scripts/test.bhs", "Wrong Workshop item or path");
    require(!identify_observed_mod(base, LR"(D:\Steam\steamapps\common\Rise of Nations\mods\..\data\rules.xml)"),
        "Vanilla file reported as a mod");
    require(!identify_observed_mod(base, LR"(F:\Alt\steamapps\workshop\content\287451\1234\test.bhs)"),
        "Another Steam app reported as RoN");
    require(!identify_observed_mod(base, LR"(mods\pack\Data\rules.xml)"), "Relative path had no engine base");

    ModObservation recorder(base, 4);
    const auto solo = recorder.enter("quick-battle");
    const auto one = recorder.file(local_file, RF_MOD_XML_PARSED);
    require(one && one->context_instance == solo.context_instance && one->source == RF_MOD_XML_PARSED,
        "File event did not retain context/source");
    require(!recorder.file(local_file, RF_MOD_XML_PARSED), "Duplicate observation within the same context");
    const auto replay = recorder.enter("replay");
    const auto read = recorder.file(workshop_file, RF_MOD_BHS_READ);
    require(read && read->context_instance == replay.context_instance, "Nested context was ignored");
    const auto exit = recorder.leave();
    require(exit && exit->kind == RF_MOD_CONTEXT_LEFT && exit->context_instance == replay.context_instance,
        "Wrong context left");
    const auto artifact = recorder.artifact(RF_MOD_SAVE_WRITER_FINISHED,
        LR"(D:\Steam\steamapps\common\Rise of Nations\savegame\Tests\match.svx)");
    require(artifact.context_instance == solo.context_instance &&
        std::string_view(artifact.file) == "savegame/Tests/match.svx", "Artifact either leaked absolute path or lost parent");
    require(recorder.leave()->context_instance == solo.context_instance && !recorder.leave(), "Unbalanced observer");
    RoNFixesModEventV1 event{};
    require(recorder.read(0, event) == RF_MOD_EVENT_GAP && event.sequence == 4, "Missing retention gap");
    require(recorder.read(event.sequence, event) == RF_MOD_EVENT_OK && event.sequence == 5,
        "Consumer cursor could not resume after gap");
    require(recorder.read(7, event) == RF_MOD_EVENT_EMPTY && event.sequence == 5, "Empty read modified the output");
    std::cout << "Mod observation contracts passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
