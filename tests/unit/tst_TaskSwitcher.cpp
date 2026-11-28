#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSignalSpy>
#include <QTest>
#include <memory>

#include "compositor/waylib/WaylibSurfaceAdapter.hpp"

void qml_register_types_Systalia_Engine();

using namespace Systalia::Compositor::WaylibBackend;

class TestTaskSwitcher final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void surfaceAdapterModelAndFocusCycleSafeWhenEmpty();
    void internalWindowRaiseAndZOrderOrdering();
    void qmlTaskSwitcherLoadsWithoutQtWaylandCompositor();

private:
    std::unique_ptr<QQmlEngine> m_engine;
};

void TestTaskSwitcher::initTestCase() {
    qml_register_types_Systalia_Engine();
    m_engine = std::make_unique<QQmlEngine>();
}

void TestTaskSwitcher::surfaceAdapterModelAndFocusCycleSafeWhenEmpty() {
    WaylibSurfaceAdapter adapter;
    QVERIFY(adapter.windowModel() != nullptr);
    QCOMPARE(adapter.windowModel()->rowCount(), 0);
    QCOMPARE(adapter.surfaceCount(), 0);
    QVERIFY(adapter.activeSurface() == nullptr);
    QVERIFY(adapter.orderedClientSurfaces().isEmpty());

    adapter.cycleFocus();
    adapter.closeActiveSurface();
    QCOMPARE(adapter.surfaceCount(), 0);
}

void TestTaskSwitcher::internalWindowRaiseAndZOrderOrdering() {
    WaylibSurfaceAdapter adapter;
    adapter.initializeInternalWindows(1280.0, 1264.0, 592.0);
    adapter.raiseInternalWindow(QStringLiteral("files"));
    adapter.raiseInternalWindow(QStringLiteral("material"));

    QVERIFY(adapter.filesWindowOpen());
    QVERIFY(adapter.materialWindowOpen());
    QVERIFY(adapter.materialWindowZOrder() > adapter.filesWindowZOrder());

    adapter.raiseInternalWindow(QStringLiteral("files"));
    QVERIFY(adapter.filesWindowZOrder() > adapter.materialWindowZOrder());
}

void TestTaskSwitcher::qmlTaskSwitcherLoadsWithoutQtWaylandCompositor() {
    QQmlComponent component(
        m_engine.get(),
        QUrl(QStringLiteral("qrc:/qt/qml/Systalia/Engine/src/qml/shell/SystaliaTaskSwitcher.qml")));
    QVERIFY2(component.status() == QQmlComponent::Ready, qPrintable(component.errorString()));

    std::unique_ptr<QObject> instance(component.create());
    QVERIFY(instance != nullptr);
    auto *item = qobject_cast<QQuickItem *>(instance.get());
    QVERIFY(item != nullptr);
    QCOMPARE(item->property("windowCount").toInt(), 0);
    QCOMPARE(item->property("enabled").toBool(), false);
}

QTEST_MAIN(TestTaskSwitcher)
#include "tst_TaskSwitcher.moc"
