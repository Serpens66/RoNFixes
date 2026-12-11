#include "rules.hpp"
#include "core/platform.hpp"

#include <MsXml6.h>
#include <algorithm>
#include <climits>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>

namespace rf::additive_mods {
namespace {
using std::filesystem::path;

template<class Interface>
struct ComRelease {
    void operator()(Interface* value) const noexcept { value->Release(); }
};

template<class Interface>
using ComPtr = std::unique_ptr<Interface, ComRelease<Interface>>;

class Bstr {
    BSTR value_{};
public:
    Bstr() = default;
    explicit Bstr(std::wstring_view value)
        : value_(SysAllocStringLen(value.data(), static_cast<UINT>(value.size()))) {
        if (!value_) throw std::bad_alloc();
    }
    ~Bstr() { SysFreeString(value_); }
    Bstr(const Bstr&) = delete;
    Bstr& operator=(const Bstr&) = delete;
    BSTR get() const { return value_; }
    BSTR* receive() { return &value_; }
    std::wstring string() const { return value_ ? std::wstring(value_, SysStringLen(value_)) : std::wstring{}; }
};

class Apartment {
    HRESULT result_ = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
public:
    Apartment() {
        if (FAILED(result_) && result_ != RPC_E_CHANGED_MODE)
            throw ContentError("Could not initialize the XML reader");
    }
    ~Apartment() { if (SUCCEEDED(result_)) CoUninitialize(); }
};

void require(bool condition, std::string_view message) {
    if (!condition) throw ContentError(std::string(message));
}

std::string location(const path& file) { return rf::utf8(file.wstring()); }

ComPtr<IXMLDOMDocument2> read_xml(const path& file) {
    std::error_code error;
    require(std::filesystem::is_regular_file(file, error), "Cannot read " + location(file));
    IXMLDOMDocument2* raw{};
    const auto created = CoCreateInstance(__uuidof(DOMDocument60), nullptr, CLSCTX_INPROC_SERVER,
                                           __uuidof(IXMLDOMDocument2), reinterpret_cast<void**>(&raw));
    require(SUCCEEDED(created), "MSXML 6 could not open " + location(file));
    ComPtr<IXMLDOMDocument2> doc(raw);
    VARIANT deny_dtd{};
    deny_dtd.vt = VT_BOOL;
    deny_dtd.boolVal = VARIANT_TRUE;
    require(SUCCEEDED(doc->put_async(VARIANT_FALSE)) &&
            SUCCEEDED(doc->put_validateOnParse(VARIANT_FALSE)) &&
            SUCCEEDED(doc->put_resolveExternals(VARIANT_FALSE)) &&
            SUCCEEDED(doc->setProperty(Bstr(L"ProhibitDTD").get(), deny_dtd)) &&
            SUCCEEDED(doc->put_preserveWhiteSpace(VARIANT_TRUE)), "Could not configure the XML reader");
    Bstr filename(std::filesystem::absolute(file).wstring());
    VARIANT source{};
    source.vt = VT_BSTR;
    source.bstrVal = filename.get();
    VARIANT_BOOL ok{};
    if (FAILED(doc->load(source, &ok)) || ok != VARIANT_TRUE) {
        IXMLDOMParseError* raw_issue{};
        doc->get_parseError(&raw_issue);
        ComPtr<IXMLDOMParseError> issue(raw_issue);
        Bstr reason;
        long line{};
        if (issue) {
            issue->get_reason(reason.receive());
            issue->get_line(&line);
        }
        throw ContentError(location(file) + ":" + std::to_string(line) + ": " + rf::utf8(reason.string()));
    }
    return doc;
}

ComPtr<IXMLDOMElement> root_of(IXMLDOMDocument2& doc) {
    IXMLDOMElement* root{};
    require(SUCCEEDED(doc.get_documentElement(&root)) && root, "Missing XML root element");
    return ComPtr<IXMLDOMElement>(root);
}

std::wstring node_name(IXMLDOMNode& node) {
    Bstr name;
    require(SUCCEEDED(node.get_nodeName(name.receive())), "Could not read the XML element name");
    return name.string();
}

std::wstring node_text(IXMLDOMNode& node) {
    Bstr text;
    require(SUCCEEDED(node.get_text(text.receive())), "Could not read XML text");
    return text.string();
}

bool has_text(std::wstring_view text) {
    return text.find_first_not_of(L" \t\r\n") != std::wstring_view::npos;
}

std::wstring attribute(IXMLDOMElement& element, std::wstring_view name) {
    struct Value {
        VARIANT data{};
        ~Value() { VariantClear(&data); }
    } value;
    require(SUCCEEDED(element.getAttribute(Bstr(name).get(), &value.data)), "Could not read XML attribute");
    if (value.data.vt != VT_BSTR || !value.data.bstrVal) return {};
    return std::wstring(value.data.bstrVal, SysStringLen(value.data.bstrVal));
}

std::vector<ComPtr<IXMLDOMNode>> children(IXMLDOMNode& node) {
    IXMLDOMNodeList* raw{};
    require(SUCCEEDED(node.get_childNodes(&raw)) && raw, "Could not read XML children");
    ComPtr<IXMLDOMNodeList> list(raw);
    std::vector<ComPtr<IXMLDOMNode>> result;
    for (;;) {
        IXMLDOMNode* child{};
        require(SUCCEEDED(list->nextNode(&child)), "Could not read XML child");
        if (!child) return result;
        result.emplace_back(child);
    }
}

std::vector<ComPtr<IXMLDOMElement>> elements(IXMLDOMNode& node, bool strict = false) {
    std::vector<ComPtr<IXMLDOMElement>> result;
    for (auto& child : children(node)) {
        DOMNodeType type{};
        require(SUCCEEDED(child->get_nodeType(&type)), "Could not read XML node type");
        if (type == NODE_ELEMENT) {
            IXMLDOMElement* element{};
            require(SUCCEEDED(child->QueryInterface(__uuidof(IXMLDOMElement), reinterpret_cast<void**>(&element))),
                    "Could not read XML element");
            result.emplace_back(element);
        } else if (strict && type != NODE_COMMENT) {
            require((type == NODE_TEXT || type == NODE_CDATA_SECTION) && !has_text(node_text(*child)),
                    "Unexpected content in rule patch");
        }
    }
    return result;
}

ComPtr<IXMLDOMElement> named_child(IXMLDOMNode& parent, std::wstring_view name, bool required) {
    ComPtr<IXMLDOMElement> result;
    for (auto& child : elements(parent)) {
        if (node_name(*child) != name) continue;
        require(!result, "Duplicate XML section " + rf::utf8(name));
        result = std::move(child);
    }
    require(!required || result, "Missing XML section " + rf::utf8(name));
    return result;
}

std::vector<std::pair<std::wstring, std::wstring>> attributes(IXMLDOMElement& element) {
    IXMLDOMNamedNodeMap* raw{};
    require(SUCCEEDED(element.get_attributes(&raw)) && raw, "Could not read XML attributes");
    ComPtr<IXMLDOMNamedNodeMap> map(raw);
    std::vector<std::pair<std::wstring, std::wstring>> result;
    for (;;) {
        IXMLDOMNode* node{};
        require(SUCCEEDED(map->nextNode(&node)), "Could not read XML attribute");
        if (!node) return result;
        ComPtr<IXMLDOMNode> owned(node);
        result.emplace_back(node_name(*owned), node_text(*owned));
    }
}

void set_attribute(IXMLDOMElement& element, std::wstring_view name, std::wstring_view value) {
    const Bstr key(name);
    const Bstr text(value);
    VARIANT data{};
    data.vt = VT_BSTR;
    data.bstrVal = text.get();
    require(SUCCEEDED(element.setAttribute(key.get(), data)), "Could not write XML attribute");
}

std::string serialize_rules(IXMLDOMDocument2& doc) {
    Bstr buffer;
    require(SUCCEEDED(doc.get_xml(buffer.receive())), "Could not serialize merged rules");
    auto xml = rf::utf8(buffer.string());
    if (xml.starts_with("<?xml")) {
        const auto end = xml.find("?>");
        require(end != std::string::npos, "Invalid XML declaration after merge");
        xml.erase(0, end + 2);
    }
    const auto first_content = xml.find_first_not_of("\r\n");
    require(first_content != std::string::npos, "Empty XML after merge");
    std::string result = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n";
    for (std::size_t n = first_content; n < xml.size(); ++n) {
        if (xml[n] == '\n' && xml[n - 1] != '\r') result += '\r';
        result += xml[n];
    }
    return result;
}

void append_text(std::vector<DescriptionRun>& output, std::wstring text, const DescriptionRun& style) {
    if (text.empty()) return;
    if (!output.empty() && output.back().bold == style.bold && output.back().italic == style.italic &&
        output.back().heading == style.heading) {
        output.back().text += text;
    } else {
        output.push_back({std::move(text), style.bold, style.italic, style.heading});
    }
}

void line_break(std::vector<DescriptionRun>& output, const DescriptionRun& style) {
    if (!output.empty() && !output.back().text.ends_with(L'\n')) append_text(output, L"\n", style);
}

void describe(IXMLDOMNode& parent, std::vector<DescriptionRun>& output, DescriptionRun style,
              unsigned depth = 0) {
    require(depth < 32, "Description markup is too deeply nested");
    const auto container = node_name(parent);
    for (auto& node : children(parent)) {
        DOMNodeType type{};
        require(SUCCEEDED(node->get_nodeType(&type)), "Could not read description markup");
        if (type == NODE_COMMENT) continue;
        if (type == NODE_TEXT || type == NODE_CDATA_SECTION) {
            auto text = node_text(*node);
            if ((container == L"DESCRIPTION" || container == L"UL") && !has_text(text)) continue;
            require(container != L"UL", "A description list must contain LI elements");
            append_text(output, std::move(text), style);
            continue;
        }
        require(type == NODE_ELEMENT, "Unsupported description node");
        const auto tag = node_name(*node);
        require(container != L"UL" || tag == L"LI", "A description list must contain LI elements");
        require(tag != L"LI" || container == L"UL", "A description list item must be in UL");
        if (tag == L"BR") {
            require(children(*node).empty(), "BR cannot contain description text");
            append_text(output, L"\n", style);
            continue;
        }
        require(tag == L"H" || tag == L"P" || tag == L"UL" || tag == L"LI" || tag == L"B" || tag == L"I",
                "Unsupported description markup " + rf::utf8(tag));
        const bool block = tag == L"H" || tag == L"P" || tag == L"UL" || tag == L"LI";
        if (block) line_break(output, style);
        auto next = style;
        next.heading = style.heading || tag == L"H";
        next.bold = style.bold || tag == L"B" || tag == L"H";
        next.italic = style.italic || tag == L"I";
        if (tag == L"LI") append_text(output, L"\u2022 ", next);
        describe(*node, output, next, depth + 1);
        if (block) line_break(output, next);
    }
}

std::string field_name(const RuleField& field) {
    return "CONSTANTS/" + rf::utf8(field.element) + "/@" + rf::utf8(field.attribute);
}

std::wstring unique_suffix() {
    GUID id{};
    require(SUCCEEDED(CoCreateGuid(&id)), "Could not allocate a staging name");
    wchar_t text[39]{};
    require(StringFromGUID2(id, text, static_cast<int>(std::size(text))) != 0, "Could not format a staging name");
    return text;
}

void write_new_file(const path& destination, std::string_view content) {
    rf::Handle file(CreateFileW(destination.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL, nullptr));
    require(static_cast<bool>(file), "Could not create " + location(destination));
    while (!content.empty()) {
        const auto length = static_cast<DWORD>((std::min)(content.size(), std::size_t{1 << 20}));
        DWORD written{};
        require(WriteFile(file.get(), content.data(), length, &written, nullptr) && written == length,
                "Could not write " + location(destination));
        content.remove_prefix(written);
    }
    require(FlushFileBuffers(file.get()), "Could not flush " + location(destination));
}

bool matches_content(const path& file, std::string_view expected) {
    std::error_code error;
    if (std::filesystem::file_size(file, error) != expected.size() || error) return false;
    std::ifstream input(file, std::ios::binary);
    if (!input) return false;
    return std::string(std::istreambuf_iterator<char>(input), {}) == expected;
}

std::string xml_escape(std::wstring_view text) {
    std::string result;
    for (const auto c : rf::utf8(text)) {
        switch (c) {
            case '&': result += "&amp;"; break;
            case '<': result += "&lt;"; break;
            case '>': result += "&gt;"; break;
            case '"': result += "&quot;"; break;
            default: result += c;
        }
    }
    return result;
}

}

std::wstring to_wide(std::string_view utf8) {
    if (utf8.empty()) return {};
    require(utf8.size() <= INT_MAX, "Invalid UTF-8 length");
    const auto length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                                            static_cast<int>(utf8.size()), nullptr, 0);
    require(length > 0, "Invalid UTF-8");
    std::wstring result(length, L'\0');
    require(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()),
                                result.data(), length) == length, "Could not decode UTF-8");
    return result;
}

ModMetadata load_mod_metadata(const path& file) {
    const Apartment apartment;
    auto doc = read_xml(file);
    auto root = root_of(*doc);
    require(node_name(*root) == L"ROOT" && attribute(*root, L"format") == L"1",
            "Unsupported RoNFixes manifest format in " + location(file));
    auto info = named_child(*root, L"INFO", true);
    ModMetadata result{attribute(*info, L"name"), attribute(*info, L"version"),
                       attribute(*info, L"description"), {}};
    require(has_text(result.name) && has_text(result.version) && has_text(result.summary),
            "RoNFixes manifest needs name, version and description in " + location(file));
    try {
        if (auto body = named_child(*root, L"DESCRIPTION", false)) describe(*body, result.description, {});
    } catch (const ContentError&) {
        result.description.clear();
    }
    if (result.description.empty() || !std::ranges::any_of(result.description,
        [](const auto& run) { return has_text(run.text); })) result.description = {{result.summary}};
    return result;
}

RulePatch load_rule_patch(const path& file, std::wstring name) {
    const Apartment apartment;
    auto doc = read_xml(file);
    auto root = root_of(*doc);
    const auto label = rf::utf8(name);
    require(node_name(*root) == L"ROOT" && attributes(*root).empty(), label + ": expected ROOT");
    auto sections = elements(*root, true);
    require(sections.size() == 1 && node_name(*sections.front()) == L"CONSTANTS" &&
            attributes(*sections.front()).empty(), label + ": expected exactly one CONSTANTS section");
    RulePatch result{std::move(name), {}};
    std::set<RuleField> seen;
    for (auto& entry : elements(*sections.front(), true)) {
        const auto tag = node_name(*entry);
        require(elements(*entry, true).empty(), label + ": expected attributes on CONSTANTS/" + rf::utf8(tag));
        auto fields = attributes(*entry);
        require(!fields.empty(), label + ": missing attributes on CONSTANTS/" + rf::utf8(tag));
        for (auto& [key, value] : fields) {
            RuleField field{tag, std::move(key)};
            require(seen.insert(field).second, label + ": duplicate " + field_name(field));
            require(has_text(value), label + ": empty " + field_name(field));
            result.changes.push_back({std::move(field), std::move(value)});
        }
    }
    require(!result.changes.empty(), label + ": no rule changes found");
    return result;
}

RuleMerge merge_rules(const path& base_path, std::span<const RulePatch> patches, const RuleChoices& choices) {
    const Apartment apartment;
    auto doc = read_xml(base_path);
    auto root = root_of(*doc);
    require(node_name(*root) == L"ROOT", "Invalid base rules " + location(base_path));
    auto constants = named_child(*root, L"CONSTANTS", true);
    auto entries = elements(*constants);
    std::map<std::wstring, IXMLDOMElement*> tags;
    for (auto& element : entries) {
        auto [position, unique] = tags.try_emplace(node_name(*element), element.get());
        if (!unique) position->second = nullptr;
    }
    std::map<RuleField, RuleRow> rows;
    for (std::size_t n = 0; n < patches.size(); ++n) {
        for (const auto& change : patches[n].changes) {
            const auto context = rf::utf8(patches[n].name) + ": " + field_name(change.field);
            const auto target = tags.find(change.field.element);
            require(target != tags.end(), context + " is unknown");
            require(target->second, context + " is ambiguous in the base rules");
            const Bstr attribute_name(change.field.attribute);
            IXMLDOMAttribute* raw{};
            require(SUCCEEDED(target->second->getAttributeNode(attribute_name.get(), &raw)) && raw,
                    context + " is unknown");
            ComPtr<IXMLDOMAttribute> attr(raw);
            auto [position, added] = rows.try_emplace(change.field);
            auto& row = position->second;
            if (added) {
                row.field = change.field;
                row.base = node_text(*attr);
            } else {
                require(row.contributions.back().patch_index != n, context + " is assigned more than once");
                row.conflict = row.conflict || row.contributions.back().value != change.value;
            }
            row.contributions.push_back({n, change.value});
        }
    }
    RuleMerge result;
    for (auto& [field, row] : rows) {
        row.result = row.contributions.back().value;
        const auto chosen = choices.find(field);
        // A stored choice can become inapplicable when a contributing mod is removed.
        if (row.conflict && chosen != choices.end() && (chosen->second == row.base ||
            std::ranges::any_of(row.contributions, [&](const auto& entry) { return entry.value == chosen->second; }))) {
            row.result = chosen->second;
        }
        if (row.result != row.base) set_attribute(*tags.at(field.element), field.attribute, row.result);
        result.rows.push_back(std::move(row));
    }
    result.xml = serialize_rules(*doc);
    return result;
}

void write_rules_cache(const path& file, std::string_view xml) {
    std::filesystem::create_directories(file.parent_path());
    if (matches_content(file, xml)) return;
    const path temporary = file.parent_path() / (L".rules-" + unique_suffix() + L".tmp");
    struct Cleanup {
        const path& file;
        ~Cleanup() { DeleteFileW(file.c_str()); }
    } cleanup{temporary};
    write_new_file(temporary, xml);
    if (MoveFileExW(temporary.c_str(), file.c_str(), MOVEFILE_WRITE_THROUGH)) return;
    require(matches_content(file, xml), "Could not publish immutable rules cache " + location(file));
}

path combination_path(const path& mods_root, std::wstring_view name) {
    require(has_text(name) && rf::utf8(name).size() <= 179 && !name.ends_with(L' ') && !name.ends_with(L'.') &&
            name.find_first_of(L"<>:\"/\\|?*") == std::wstring_view::npos &&
            std::ranges::none_of(name, [](wchar_t c) { return c < L' '; }),
            "Choose a valid combination name of up to 179 UTF-8 bytes");
    return mods_root / (L"RoNFixes - " + std::wstring(name));
}

path save_combination(const path& mods_root, std::wstring_view name, std::string_view xml) {
    const auto destination = combination_path(mods_root, name);
    require(!std::filesystem::exists(destination), "A combination named " + rf::utf8(name) + " already exists");
    std::filesystem::create_directories(mods_root);
    // Stage alongside the mods directory so an in-progress package cannot be discovered by the game.
    const auto stage = mods_root.parent_path() / (L".ronfixes-mod-" + unique_suffix());
    require(std::filesystem::create_directory(stage), "Could not create the combination staging folder");
    struct Cleanup {
        const path& stage;
        ~Cleanup() {
            DeleteFileW((stage / L"Data" / L"rules.xml").c_str());
            RemoveDirectoryW((stage / L"Data").c_str());
            DeleteFileW((stage / L"info.xml").c_str());
            RemoveDirectoryW(stage.c_str());
        }
    } cleanup{stage};
    std::filesystem::create_directory(stage / L"Data");
    const auto rules = stage / L"Data" / L"rules.xml";
    write_new_file(rules, xml);
    const Apartment apartment;
    auto check_doc = read_xml(rules);
    auto check_root = root_of(*check_doc);
    require(node_name(*check_root) == L"ROOT", "Invalid root in generated rules");
    named_child(*check_root, L"CONSTANTS", true);
    constexpr std::string_view summary = "RoNFixes rules combination";
    // Keep the summary short: vanilla composes it with the name, localized
    // local marker and size before writing it to a 512-byte field.
    const auto size = std::to_string(xml.size());
    const std::string manifest = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n<ROOT>\r\n"
        "  <INFO name=\"" + xml_escape(name) + "\" description=\"" + std::string(summary) + "\" version=\"1\"/>\r\n"
        "  <FILES size=\"" + size + "\" complete=\"1\">\r\n"
        "    <FILE path=\"Data\" size=\"0\" directory=\"1\"/>\r\n"
        "    <FILE path=\"Data\\rules.xml\" size=\"" + size + "\" directory=\"0\"/>\r\n"
        "  </FILES>\r\n</ROOT>\r\n";
    write_new_file(stage / L"info.xml", manifest);
    require(MoveFileExW(stage.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH),
            "Could not save combination " + rf::utf8(name) + ". Check for an existing package with that name.");
    return destination;
}

}
