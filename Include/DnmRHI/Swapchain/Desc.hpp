#pragma once

#include <DnmRHI/Types.hpp>
#include <DnmRHI/Image/Flags.hpp>
#include <string>

namespace DnmRHI {
    enum class WindowPlatform : u8 {
        eHeadless,
        eWin32,
        eWayland,
        eXcb,
        eXLib,
    };

    enum class ColorSpaceFlagBit : u8 {
        eLinear = 1 << 0,
        eSrgb = 2 << 0,
        //TODO: hdr things
    };
    using ColorSpaceFlags = Flags<ColorSpaceFlagBit>;

    enum class VSyncFlagBit : u8 {
        eImmediate = 1 << 0,
        eFifo = 2 << 0,
        eMailbox = 3 << 0,
        eFifoRelexed = 4 << 0,
        eFifoLastestReady = 5 << 0
    };
    using VSyncFlags = Flags<VSyncFlagBit>;
    
    // TODO: write consturcter and helper funcs
    struct WindowInfo {
        WindowPlatform platform{WindowPlatform::eHeadless};
        union {
            struct Win32 {
                void *hinstance;
                void *hwnd;
            } win32_handle;
            struct XLib {
                void *dpy;
                u64 window;
            } xlib_handle;
            struct Xcb {
                void *connection;
                u32 window;
            } xcb_handle;
            struct Wayland {
                void *display;
                void *surface;
            } wayland_handle;
            struct Headless {} headless;
        };

        constexpr auto &SetWindowPlatform(WindowPlatform platform) noexcept { this->platform = platform; return *this; }
        constexpr auto &SetHeadless() noexcept { 
            platform = WindowPlatform::eHeadless;
            this->headless = {}; return *this;
        }
        constexpr auto &SetWin32(void *hinstance, void *hwnd) noexcept {
            platform = WindowPlatform::eWin32;
            this->win32_handle = {hinstance, hwnd}; return *this;
        }
        constexpr auto &SetXLib(void *dpy, u64 window) noexcept { 
            platform = WindowPlatform::eXLib;
            this->xlib_handle = {dpy, window}; return *this; 
        }
        constexpr auto &SetXcb(void *connection, u32 window) noexcept { 
            platform = WindowPlatform::eXcb;
            this->xcb_handle = {connection, window}; return *this; 
        }
        constexpr auto &SetWayland(void *display, void *surface) noexcept { 
            platform = WindowPlatform::eWayland;
            this->wayland_handle = {display, surface}; return *this; 
        }
    };

    struct SwapchainCapabilities {
        VSyncFlags supported_vsync;
        ColorSpaceFlags supported_color_space;
        ImageFlags supported_image_flags;
        u32 min_image_count;
        u32 max_image_count;
        Extent2D min_extent;
        Extent2D max_extent;
    };

    struct SwapchainSettings {
        VSyncFlagBit vsync;
        ColorSpaceFlagBit color_space;
        ImageFlags image_flags;
        u32 image_count;
        Extent2D extent;
    
        constexpr auto &SetVSync(VSyncFlagBit vsync) noexcept { this->vsync = vsync; return *this; }
        constexpr auto &SetColorSpace(ColorSpaceFlagBit color_space) noexcept { this->color_space = color_space; return *this; }
        constexpr auto &SetImageFlags(ImageFlags image_flags) noexcept { this->image_flags = image_flags; return *this; }
        constexpr auto &SetExtent(Extent2D extent) noexcept { this->extent = extent; return *this; }
        constexpr auto &SetImageCount(u32 image_count) noexcept { this->image_count = image_count; return *this; }
    };

    struct SwapchainDesc {
        std::string name{};
        WindowInfo window{};

        constexpr auto &SetName(std::string_view name) noexcept { this->name = name; return *this; }
        constexpr auto &SetWindow(const WindowInfo &window) noexcept { this->window = window; return *this; }
    };
}

template <> struct DnmRHI::FlagTraits<DnmRHI::ColorSpaceFlagBit> {
    static constexpr b8 is_bitmask = true;
};

template <> struct DnmRHI::FlagTraits<DnmRHI::VSyncFlagBit> {
    static constexpr b8 is_bitmask = true;
};