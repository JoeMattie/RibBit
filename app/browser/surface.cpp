#include "app.h"
#include "Browser.h"
#include "Surface.h"

void refreshDesktop()
{
    desktopModel().refreshHeardPlayhead();
}

static Surface& surface()
{
    static Surface instance{desktopRoot()};
    return instance;
}

extern "C" {
[[clang::export_name("resize")]] void resize(int w, int h)
{
    surface().resize(w, h);
}

[[clang::export_name("attach")]] void attach()
{
    attachPeer(desktopRoot());
}

[[clang::export_name("paint")]] const unsigned char* paint()
{
    return surface().paint();
}
}
