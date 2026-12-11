#include "core/platform.hpp"
#include "fixes/graphics_device_diagnostics/module.hpp"
#include <d3d11.h>
#include <dxgi.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <stdexcept>

namespace {
using Bytes = std::initializer_list<std::uint8_t>;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<std::size_t Size>
struct ComFixture {
    std::array<std::uintptr_t, Size> entries{};
    std::uintptr_t* table = entries.data();

    template<class Interface>
    Interface* as() noexcept { return reinterpret_cast<Interface*>(&table); }

    template<class Callback>
    void slot(std::size_t index, Callback callback) noexcept {
        entries[index] = reinterpret_cast<std::uintptr_t>(callback);
    }
};

ComFixture<43> render_device;
ComFixture<8> dxgi_device;
ComFixture<10> adapter;
ComFixture<18> swap_chain;
D3D11_BUFFER_DESC buffer_description{};
D3D11_SUBRESOURCE_DATA index_data{};
ID3D11Buffer* created_buffer{};
D3D11_TEXTURE2D_DESC texture_description{};
D3D11_RENDER_TARGET_VIEW_DESC view_description{};
ID3D11Texture2D* created_texture{};
ID3D11RenderTargetView* created_view{};

constexpr std::uintptr_t fixture_buffer = 0x1234;
constexpr std::uintptr_t fixture_texture = 0x4321;
constexpr std::uintptr_t fixture_view = 0x5678;
HRESULT result = S_OK;
HRESULT removal_reason = DXGI_ERROR_DEVICE_HUNG;
unsigned creation_queries{}, reason_queries{}, index_calls{}, present_calls{}, resize_calls{};
unsigned texture_calls{}, view_calls{};
unsigned swap_device_queries{}, device_releases{}, adapter_releases{}, dxgi_releases{};
bool arguments_match = true;

HRESULT WINAPI create_buffer(ID3D11Device* self, const D3D11_BUFFER_DESC* description,
                             const D3D11_SUBRESOURCE_DATA* initial, ID3D11Buffer** out) noexcept {
    ++index_calls;
    arguments_match &= self == render_device.as<ID3D11Device>() && description == &buffer_description &&
        initial == &index_data && out == &created_buffer;
    *out = SUCCEEDED(result) ? reinterpret_cast<ID3D11Buffer*>(fixture_buffer) : nullptr;
    return result;
}

HRESULT WINAPI create_texture(ID3D11Device* self, const D3D11_TEXTURE2D_DESC* description,
                              const D3D11_SUBRESOURCE_DATA* initial, ID3D11Texture2D** out) noexcept {
    ++texture_calls;
    arguments_match &= self == render_device.as<ID3D11Device>() && description == &texture_description &&
        initial == nullptr && out == &created_texture;
    *out = SUCCEEDED(result) ? reinterpret_cast<ID3D11Texture2D*>(fixture_texture) : nullptr;
    return result;
}

HRESULT WINAPI create_view(ID3D11Device* self, ID3D11Resource* resource,
                           const D3D11_RENDER_TARGET_VIEW_DESC* description, ID3D11RenderTargetView** out) noexcept {
    ++view_calls;
    arguments_match &= self == render_device.as<ID3D11Device>() &&
        resource == reinterpret_cast<ID3D11Resource*>(fixture_texture) && description == &view_description &&
        out == &created_view;
    *out = SUCCEEDED(result) ? reinterpret_cast<ID3D11RenderTargetView*>(fixture_view) : nullptr;
    return result;
}

HRESULT WINAPI query_device(ID3D11Device* self, REFIID iid, void** out) noexcept {
    ++creation_queries;
    arguments_match &= self == render_device.as<ID3D11Device>() && iid == __uuidof(IDXGIDevice);
    *out = dxgi_device.as<IDXGIDevice>();
    return S_OK;
}

HRESULT WINAPI get_removed_reason(ID3D11Device* self) noexcept {
    ++reason_queries;
    arguments_match &= self == render_device.as<ID3D11Device>();
    return removal_reason;
}

ULONG WINAPI release_device(ID3D11Device* self) noexcept {
    ++device_releases;
    arguments_match &= self == render_device.as<ID3D11Device>();
    return 1;
}

HRESULT WINAPI get_adapter(IDXGIDevice* self, IDXGIAdapter** out) noexcept {
    arguments_match &= self == dxgi_device.as<IDXGIDevice>();
    *out = adapter.as<IDXGIAdapter>();
    return S_OK;
}

ULONG WINAPI release_dxgi(IDXGIDevice* self) noexcept {
    ++dxgi_releases;
    arguments_match &= self == dxgi_device.as<IDXGIDevice>();
    return 1;
}

HRESULT WINAPI adapter_description(IDXGIAdapter* self, DXGI_ADAPTER_DESC* out) noexcept {
    arguments_match &= self == adapter.as<IDXGIAdapter>();
    *out = {};
    constexpr wchar_t name[] = L"Test Display Adapter";
    std::memcpy(out->Description, name, sizeof(name));
    out->VendorId = 0xABCD;
    out->DeviceId = 0xEF12;
    return S_OK;
}

HRESULT WINAPI adapter_driver(IDXGIAdapter* self, REFGUID iid, LARGE_INTEGER* out) noexcept {
    arguments_match &= self == adapter.as<IDXGIAdapter>() && iid == __uuidof(IDXGIDevice);
    out->QuadPart = 0x001f000000640001;
    return S_OK;
}

ULONG WINAPI release_adapter(IDXGIAdapter* self) noexcept {
    ++adapter_releases;
    arguments_match &= self == adapter.as<IDXGIAdapter>();
    return 1;
}

HRESULT WINAPI present(IDXGISwapChain* self, UINT interval, UINT flags) noexcept {
    ++present_calls;
    arguments_match &= self == swap_chain.as<IDXGISwapChain>() && interval == 2 && flags == 0;
    return result;
}

HRESULT WINAPI resize(IDXGISwapChain* self, UINT count, UINT width, UINT height,
                       DXGI_FORMAT format, UINT flags) noexcept {
    ++resize_calls;
    arguments_match &= self == swap_chain.as<IDXGISwapChain>() && count == 0 && width == 0 &&
        height == 0 && format == DXGI_FORMAT_UNKNOWN && flags == 2;
    return result;
}

HRESULT WINAPI swap_chain_device(IDXGISwapChain* self, REFIID iid, void** out) noexcept {
    ++swap_device_queries;
    arguments_match &= self == swap_chain.as<IDXGISwapChain>() && iid == __uuidof(ID3D11Device);
    *out = render_device.as<ID3D11Device>();
    return S_OK;
}

struct FixtureCode {
    using Address = std::uint8_t*;
    static constexpr std::size_t size = 0x1000;
    Address base = static_cast<Address>(VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));

    FixtureCode() { check(base != nullptr, "could not allocate fixture code"); }
    ~FixtureCode() { VirtualFree(base, 0, MEM_RELEASE); }

    std::uint32_t emit(std::uint32_t offset, Bytes bytes) const {
        std::memcpy(base + offset, bytes.begin(), bytes.size());
        return offset + static_cast<std::uint32_t>(bytes.size());
    }

    template<class Function>
    Function at(std::uint32_t offset) const { return reinterpret_cast<Function>(base + offset); }
};

struct LogFile {
    std::filesystem::path path;

    LogFile() {
        wchar_t directory[MAX_PATH]{}, file[MAX_PATH]{};
        const auto length = GetTempPathW(MAX_PATH, directory);
        check(length > 0 && length < MAX_PATH, "could not read temporary directory");
        check(GetTempFileNameW(directory, L"rfg", 0, file) != 0, "could not create fixture log");
        path = file;
        rf::configure_runtime_log(path);
    }

    ~LogFile() {
        try { rf::configure_runtime_log(L"NUL"); } catch (...) {}
        DeleteFileW(path.c_str());
    }

    std::string read() const {
        const auto bytes = rf::read_file(path);
        return std::string(bytes.begin(), bytes.end());
    }
};

void test_diagnostics() {
    render_device.slot(0, query_device);
    render_device.slot(2, release_device);
    render_device.slot(3, create_buffer);
    render_device.slot(5, create_texture);
    render_device.slot(9, create_view);
    render_device.slot(39, get_removed_reason);
    dxgi_device.slot(2, release_dxgi);
    dxgi_device.slot(7, get_adapter);
    adapter.slot(2, release_adapter);
    adapter.slot(8, adapter_description);
    adapter.slot(9, adapter_driver);
    swap_chain.slot(7, swap_chain_device);
    swap_chain.slot(8, present);
    swap_chain.slot(13, resize);

    FixtureCode code;
    auto requests = rf::graphics_device_diagnostics::requests();
    const auto at = [&](std::string_view name, std::uint32_t offset) {
        const auto entry = std::ranges::find(requests, name, &rf::HookRequest::name);
        check(entry != requests.end(), "expected diagnostic hook is absent");
        entry->rva = offset;
        return *entry;
    };

    // The tiny wrappers construct the native register and stack inputs. The
    // guarded instructions below are kept independent of the hook's byte table.
    constexpr std::uint32_t make_device = 0x100, make_index = 0x200, flip = 0x300, change_size = 0x400;
    constexpr std::uint32_t make_texture = 0x500, make_texture_view = 0x600;
    auto site = code.emit(make_device, {0x55, 0x8b, 0xec, 0x56, 0x8d, 0x75, 0x08});
    const auto creation = at("device_created", site);
    code.emit(site, {0x8b, 0x06, 0x8d, 0x55, 0xe0, 0x5e, 0xc9, 0xc3});

    site = code.emit(make_index, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x68, 0x8b, 0x4d, 0x08,
        0x8b, 0x11, 0xff, 0x75, 0x14, 0xff, 0x75, 0x10, 0xff, 0x75, 0x0c, 0x51});
    const auto index = at("index_buffer", site);
    code.emit(site, {0xff, 0x52, 0x0c, 0x89, 0x45, 0x98, 0xc9, 0xc3});

    site = code.emit(flip, {0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x54, 0x24, 0x08, 0x8b, 0x02, 0x6a, 0x00});
    const auto frame = at("present", site);
    code.emit(site, {0xff, 0xb1, 0x50, 0x05, 0x00, 0x00, 0x52, 0xff, 0x50, 0x20, 0xc3});

    site = code.emit(change_size, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x08,
        0x6a, 0x02, 0x6a, 0x00, 0x6a, 0x00, 0x6a, 0x00, 0x6a, 0x00, 0x50});
    const auto resize_site = at("resize_buffers", site);
    code.emit(site, {0xff, 0x51, 0x34, 0x85, 0xc0, 0xc3});
    site = code.emit(make_texture, {0x55, 0x8b, 0xec, 0x81, 0xec, 0xbc, 0, 0, 0,
        0x8b, 0x4d, 0x08, 0x8b, 0x01, 0xff, 0x75, 0x14, 0xff, 0x75, 0x10, 0xff, 0x75, 0x0c, 0x51});
    const auto texture = at("texture", site);
    code.emit(site, {0xff, 0x50, 0x14, 0x89, 0x85, 0x44, 0xff, 0xff, 0xff, 0xc9, 0xc3});

    site = code.emit(make_texture_view, {0x55, 0x8b, 0xec, 0x81, 0xec, 0xa8, 0, 0, 0,
        0x8b, 0x4d, 0x08, 0x8b, 0x11, 0xff, 0x75, 0x14, 0xff, 0x75, 0x10, 0xff, 0x75, 0x0c, 0x51});
    const auto view = at("texture_view", site);
    code.emit(site, {0xff, 0x52, 0x24, 0x89, 0x85, 0x58, 0xff, 0xff, 0xff, 0xc9, 0xc3});
    check(FlushInstructionCache(GetCurrentProcess(), code.base, code.size) != 0, "fixture instruction cache");

    const std::array hooks{creation, index, frame, resize_site, texture, view};
    rf::HookManager manager(code.base, code.size);
    code.base[index.rva] ^= 1;
    bool rejected = false;
    try { manager.install("bad", hooks); } catch (const std::runtime_error&) { rejected = true; }
    code.base[index.rva] ^= 1;
    check(rejected && manager.count() == 0, "changed instruction must reject the entire batch");
    manager.install("diagnostic", hooks);

    LogFile log;
    auto* device = render_device.as<ID3D11Device>();
    auto* chain = swap_chain.as<IDXGISwapChain>();
    std::array<UINT, 0x554 / sizeof(UINT)> graph{};
    graph[0x550 / sizeof(UINT)] = 2;
    const auto native_creation = code.at<ID3D11Device*(__cdecl*)(ID3D11Device*)>(make_device);
    const auto native_index = code.at<HRESULT(__cdecl*)(ID3D11Device*, const D3D11_BUFFER_DESC*,
        const D3D11_SUBRESOURCE_DATA*, ID3D11Buffer**)>(make_index);
    const auto native_present = code.at<HRESULT(__cdecl*)(const UINT*, IDXGISwapChain*)>(flip);
    const auto native_resize = code.at<HRESULT(__cdecl*)(IDXGISwapChain*)>(change_size);
    const auto native_texture = code.at<HRESULT(__cdecl*)(ID3D11Device*, const D3D11_TEXTURE2D_DESC*,
        const D3D11_SUBRESOURCE_DATA*, ID3D11Texture2D**)>(make_texture);
    const auto native_view = code.at<HRESULT(__cdecl*)(ID3D11Device*, ID3D11Resource*,
        const D3D11_RENDER_TARGET_VIEW_DESC*, ID3D11RenderTargetView**)>(make_texture_view);

    check(native_creation(device) == device, "creation result survives native instructions");
    check(native_index(device, &buffer_description, &index_data, &created_buffer) == S_OK &&
        created_buffer == reinterpret_cast<ID3D11Buffer*>(fixture_buffer), "successful index allocation passthrough");
    check(native_texture(device, &texture_description, nullptr, &created_texture) == S_OK &&
        created_texture == reinterpret_cast<ID3D11Texture2D*>(fixture_texture), "texture allocation passthrough");
    const auto resource = reinterpret_cast<ID3D11Resource*>(created_texture);
    check(native_view(device, resource, &view_description, &created_view) == S_OK &&
        created_view == reinterpret_cast<ID3D11RenderTargetView*>(fixture_view), "texture view creation passthrough");
    result = E_OUTOFMEMORY;
    check(native_index(device, &buffer_description, &index_data, &created_buffer) == E_OUTOFMEMORY &&
        !created_buffer, "ordinary resource failure passthrough");
    result = DXGI_STATUS_OCCLUDED;
    check(native_present(graph.data(), chain) == DXGI_STATUS_OCCLUDED, "Present status passthrough");
    check(log.read().empty() && reason_queries == 0 && swap_device_queries == 0, "only device loss is reported");

    result = DXGI_ERROR_DEVICE_REMOVED;
    check(native_index(device, &buffer_description, &index_data, &created_buffer) == result,
          "device removal HRESULT passthrough");
    check(native_present(graph.data(), chain) == result, "duplicate removal HRESULT passthrough");
    const auto first_log = log.read();
    check(first_log.find("operation=CreateBuffer(index) site=d3dgl.dll+0x347A1 hresult=0x887A0005 "
        "removed_reason=0x887A0006") != std::string::npos, "resource error and actual removal reason logged");
    check(first_log.find("adapter=\"Test Display Adapter\" vendor=0xABCD device=0xEF12") != std::string::npos &&
        first_log.find("driver=31.0.100.1") != std::string::npos, "adapter and driver metadata logged");
    check(std::ranges::count(first_log, '\n') == 1 && reason_queries == 1, "same device only reported once");

    check(native_creation(device) == device, "next device generation may reuse the same address");
    result = DXGI_ERROR_DEVICE_RESET;
    check(native_present(graph.data(), chain) == result, "Present reset passthrough");
    check(log.read().find("operation=Present site=d3dgl.dll+0x232AE hresult=0x887A0007") != std::string::npos,
          "Present can be the first failing call on a new device");

    check(native_creation(device) == device, "third device generation confirmed");
    result = DXGI_ERROR_DRIVER_INTERNAL_ERROR;
    check(native_resize(chain) == result, "ResizeBuffers driver error passthrough");
    check(native_creation(device) == device, "fourth device generation confirmed");
    result = DXGI_ERROR_DEVICE_HUNG;
    check(native_texture(device, &texture_description, nullptr, &created_texture) == result && !created_texture,
        "texture failure passthrough");
    check(native_view(device, resource, &view_description, &created_view) == result && !created_view,
        "duplicate removal in texture view passthrough");
    const auto final_log = log.read();
    check(final_log.find("operation=ResizeBuffers site=d3dgl.dll+0x1BBCC hresult=0x887A0020") != std::string::npos,
          "ResizeBuffers can be the first failing call on a new device");
    check(final_log.find("operation=CreateTexture2D site=d3dgl.dll+0x52857 hresult=0x887A0006") != std::string::npos,
          "texture creation can be the first failing call on a new device");
    check(std::ranges::count(final_log, '\n') == 4 && reason_queries == 4, "one line and reason per generation");
    check(arguments_match && index_calls == 3 && present_calls == 3 && resize_calls == 1 &&
        texture_calls == 2 && view_calls == 2 && swap_device_queries == 3 && device_releases == 3 &&
        creation_queries == 4 && adapter_releases == 4 && dxgi_releases == 4,
        "all original arguments and COM reference boundaries");

    manager.remove("diagnostic");
    check(manager.count() == 0, "diagnostic hook rollback");
    for (const auto& hook : hooks)
        check(std::memcmp(code.base + hook.rva, hook.expected.data(), hook.expected.size()) == 0, "restored bytes");
}
}

int main() {
    try {
        test_diagnostics();
        std::cout << "Device diagnostics preserve native outcomes, limit reports per device, and restore hooks\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
