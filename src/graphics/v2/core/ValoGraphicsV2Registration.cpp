#include "ValoBackdropProviderV2.hpp"
#include "ValoGlassItemV2.hpp"
#include "ValoOpticalContext.hpp"
#include "ValoShadowItemV2.hpp"

#include <QCoreApplication>
#include <QQmlEngine>

namespace {

void registerValoGraphicsV2QmlTypes() {
    using namespace Systalia::Gfx::V2;
    qmlRegisterType<ValoOpticalContext>("Systalia.Engine", 1, 0, "ValoOpticalContext");
    qmlRegisterType<ValoBackdropProviderV2>("Systalia.Engine", 1, 0, "ValoBackdropProviderV2");
    qmlRegisterType<ValoGlassItemV2>("Systalia.Engine", 1, 0, "ValoGlassItemV2");
    qmlRegisterType<ValoShadowItemV2>("Systalia.Engine", 1, 0, "ValoShadowItemV2");
}

Q_COREAPP_STARTUP_FUNCTION(registerValoGraphicsV2QmlTypes)

} // namespace
