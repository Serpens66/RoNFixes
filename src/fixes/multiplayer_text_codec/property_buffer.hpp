#pragma once
#include <cstddef>
#include <cstring>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace rf::multiplayer_text_codec {
struct Properties {
    char** keys{};
    char** values{};
    unsigned count{};
};
using Property = std::pair<std::string_view, std::string_view>;
using NullableProperty = std::pair<std::string_view, std::optional<std::string_view>>;
struct ArrayAllocator {
    void* (__cdecl* allocate)(std::size_t);
    void (__cdecl* release)(void*);
};

// The caller's inlined delete[] paths require allocations from the native module.
// This builder owns every partial allocation until release_to_native() commits.
class PropertyBuffer {
public:
    PropertyBuffer(std::span<const Property> input, ArrayAllocator allocator)
        : allocator_(allocator) { initialize(input); }
    PropertyBuffer(std::span<const NullableProperty> input, ArrayAllocator allocator)
        : allocator_(allocator) { initialize(input); }
    PropertyBuffer(const PropertyBuffer&) = delete;
    PropertyBuffer& operator=(const PropertyBuffer&) = delete;
    ~PropertyBuffer() { clear(); }
    Properties release_to_native() noexcept { return std::exchange(data_, {}); }

private:
    static std::optional<std::string_view> view(std::string_view value){return value;}
    static std::optional<std::string_view> view(std::optional<std::string_view> value){return value;}
    template<class T> void initialize(std::span<const T> input) {
        if (!allocator_.allocate || !allocator_.release)
            throw std::invalid_argument("Missing native array allocator");
        if (input.size() > 30)
            throw std::length_error("Property array capacity exceeded");
        for (const auto& [key, value] : input) {
            if (key.empty() || key.find('\0') != key.npos || (view(value) && view(value)->find('\0') != view(value)->npos))
                throw std::invalid_argument("Property is not representable as a C string");
            if (key.size() == (std::numeric_limits<std::size_t>::max)() ||
                (view(value) && view(value)->size() == (std::numeric_limits<std::size_t>::max)()))
                throw std::length_error("Property length overflow");
        }
        if (input.empty()) return;
        try {
            data_.count = static_cast<unsigned>(input.size());
            data_.keys = array(data_.count);
            data_.values = array(data_.count);
            for (unsigned i = 0; i < data_.count; ++i) {
                data_.keys[i] = copy(input[i].first);
                if(auto value=view(input[i].second))data_.values[i] = copy(*value);
            }
        } catch (...) {
            clear();
            throw;
        }
    }
    void* allocate(std::size_t bytes) {
        auto p = allocator_.allocate(bytes);
        if (!p) throw std::bad_alloc();
        return p;
    }
    char** array(unsigned count) {
        auto p = static_cast<char**>(allocate(count * sizeof(char*)));
        std::memset(p, 0, count * sizeof(char*));
        return p;
    }
    char* copy(std::string_view text) {
        auto p = static_cast<char*>(allocate(text.size() + 1));
        if (!text.empty()) std::memcpy(p, text.data(), text.size());
        p[text.size()] = '\0';
        return p;
    }
    void clear() noexcept {
        for (unsigned i = 0; i < data_.count; ++i) {
            if (data_.keys && data_.keys[i]) allocator_.release(data_.keys[i]);
            if (data_.values && data_.values[i]) allocator_.release(data_.values[i]);
        }
        if (data_.keys) allocator_.release(data_.keys);
        if (data_.values) allocator_.release(data_.values);
        data_ = {};
    }
    ArrayAllocator allocator_;
    Properties data_;
};
}
