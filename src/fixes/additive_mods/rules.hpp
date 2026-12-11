#pragma once

#include <compare>
#include <filesystem>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace rf::additive_mods {

class ContentError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct RuleField {
    std::wstring element;
    std::wstring attribute;
    auto operator<=>(const RuleField&) const = default;
};

struct RuleChange {
    RuleField field;
    std::wstring value;
};

struct RulePatch {
    std::wstring name;
    std::vector<RuleChange> changes;
};

struct RuleContribution {
    std::size_t patch_index;
    std::wstring value;
};

struct RuleRow {
    RuleField field;
    std::wstring base;
    std::vector<RuleContribution> contributions;
    std::wstring result;
    bool conflict{};
};

using RuleChoices = std::map<RuleField, std::wstring>;

struct RuleMerge {
    std::vector<RuleRow> rows;
    std::string xml;
};

struct DescriptionRun {
    std::wstring text;
    bool bold{};
    bool italic{};
    bool heading{};
};

struct ModMetadata {
    std::wstring name;
    std::wstring version;
    std::wstring summary;
    std::vector<DescriptionRun> description;
};

std::wstring to_wide(std::string_view utf8);
ModMetadata load_mod_metadata(const std::filesystem::path& path);
RulePatch load_rule_patch(const std::filesystem::path& path, std::wstring name);
RuleMerge merge_rules(const std::filesystem::path& base_path, std::span<const RulePatch> patches,
                      const RuleChoices& choices = {});
void write_rules_cache(const std::filesystem::path& path, std::string_view xml);
std::filesystem::path combination_path(const std::filesystem::path& mods_root, std::wstring_view name);
std::filesystem::path save_combination(const std::filesystem::path& mods_root, std::wstring_view name,
                                       std::string_view xml);

}
