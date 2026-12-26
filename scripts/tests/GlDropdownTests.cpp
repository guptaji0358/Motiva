// Regression test: a GlDropdown must open on a click, and a click on one of
// its rows must select that row (headless: real GlCanvas, synthetic mouse
// events, no paint, no window shown).
#include "GlUi.h"

#include <QtTest>
#include <QMouseEvent>

class GlDropdownTests : public QObject {
    Q_OBJECT

    // Geometry the test clicks: a 400x60 dropdown at (20,20).
    // Field = centre-y 50, 34 px tall; popup starts 4 px under it.
    static QPointF fieldPoint() { return QPointF(300, 50); }
    static QPointF rowPoint(int row) { return QPointF(204, 93 + 34 * row); }

    static void hover(GlCanvas& c, const QPointF& p) {
        QMouseEvent move(QEvent::MouseMove, p, p, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&c, &move);
    }
    static void doubleClick(GlCanvas& c, const QPointF& p) {
        QMouseEvent dbl(QEvent::MouseButtonDblClick, p, p, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&c, &dbl);
        QMouseEvent release(QEvent::MouseButtonRelease, p, p, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&c, &release);
    }
    static void click(GlCanvas& c, const QPointF& p) {
        QMouseEvent press(QEvent::MouseButtonPress, p, p, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&c, &press);
        QMouseEvent release(QEvent::MouseButtonRelease, p, p, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&c, &release);
    }

private slots:
    void clickingFieldOpensThenRowSelects() {
        GlCanvas canvas;
        canvas.resize(800, 600);
        auto* dd = new GlDropdown(&canvas);
        dd->setRect(QRectF(20, 20, 400, 60));
        dd->addItems({"Alpha", "Beta", "Gamma"});
        QCOMPARE(dd->currentIndex(), -1);

        click(canvas, fieldPoint());
        QVERIFY2(canvas.popup() == dd, "clicking the field must open the list");

        click(canvas, rowPoint(2));
        QVERIFY2(canvas.popup() == nullptr, "clicking a row must close the list");
        QCOMPARE(dd->currentIndex(), 2);
        QCOMPARE(dd->currentData().isValid(), false);
    }

    void hoverThenClickRowSelects() {
        GlCanvas canvas;
        canvas.resize(800, 600);
        auto* dd = new GlDropdown(&canvas);
        dd->setRect(QRectF(20, 20, 400, 60));
        dd->addItems({"Alpha", "Beta", "Gamma"});
        hover(canvas, fieldPoint());
        click(canvas, fieldPoint());
        QVERIFY(canvas.popup() == dd);
        hover(canvas, rowPoint(1));
        hover(canvas, rowPoint(2));
        click(canvas, rowPoint(2));
        QCOMPARE(dd->currentIndex(), 2);
    }

    void doubleClickOnRowSelects() {
        GlCanvas canvas;
        canvas.resize(800, 600);
        auto* dd = new GlDropdown(&canvas);
        dd->setRect(QRectF(20, 20, 400, 60));
        dd->addItems({"Alpha", "Beta", "Gamma"});
        click(canvas, fieldPoint());
        QVERIFY(canvas.popup() == dd);
        doubleClick(canvas, rowPoint(1));
        QCOMPARE(dd->currentIndex(), 1);
    }

    void destroyingAnOpenDropdownClearsThePopup() {
        GlCanvas canvas;
        canvas.resize(800, 600);
        auto* dd = new GlDropdown(&canvas);
        dd->setRect(QRectF(20, 20, 400, 60));
        dd->addItems({"Alpha", "Beta", "Gamma"});
        click(canvas, fieldPoint());
        QVERIFY(canvas.popup() == dd);
        delete dd; // e.g. a page or row rebuilt while its list is open
        QVERIFY2(canvas.popup() == nullptr, "a destroyed dropdown must not stay the canvas popup");
    }

    void selectingAnotherRowAfterReopenChangesSelection() {
        GlCanvas canvas;
        canvas.resize(800, 600);
        auto* dd = new GlDropdown(&canvas);
        dd->setRect(QRectF(20, 20, 400, 60));
        dd->addItems({"Alpha", "Beta", "Gamma"});
        dd->setCurrentIndex(0);

        click(canvas, fieldPoint());
        QVERIFY(canvas.popup() == dd);
        click(canvas, rowPoint(1));
        QCOMPARE(dd->currentIndex(), 1);

        click(canvas, fieldPoint());
        QVERIFY2(canvas.popup() == dd, "the field must reopen after a selection");
        click(canvas, rowPoint(0));
        QCOMPARE(dd->currentIndex(), 0);
    }
};

QTEST_MAIN(GlDropdownTests)
#include "GlDropdownTests.moc"
