#include "arranger.h"

#include <QTest>

using Arranger::Layout;

class TestArranger : public QObject
{
    Q_OBJECT

    const QRect area{100, 50, 1920, 1018};
    const QList<QSize> three{{480, 300}, {320, 200}, {400, 400}};

    static bool overlap(const QList<QRect> &rects)
    {
        for (int a = 0; a < rects.size(); ++a) {
            for (int b = a + 1; b < rects.size(); ++b) {
                if (rects[a].intersects(rects[b])) {
                    return true;
                }
            }
        }
        return false;
    }

private Q_SLOTS:
    void everythingFits_data()
    {
        QTest::addColumn<int>("layout");
        QTest::addColumn<int>("count");
        for (int layout = 0; layout <= int(Layout::Stack); ++layout) {
            for (const int count : {1, 2, 5, 12, 40}) {
                QTest::addRow("layout %d, %d previews", layout, count) << layout << count;
            }
        }
    }
    void everythingFits()
    {
        QFETCH(int, layout);
        QFETCH(int, count);
        QList<QSize> sizes;
        for (int i = 0; i < count; ++i) {
            sizes << three.at(i % 3);
        }
        const QList<QRect> rects = Arranger::arrange(Layout(layout), sizes, area);
        QCOMPARE(rects.size(), count);
        for (int i = 0; i < count; ++i) {
            QVERIFY(area.contains(rects[i]));
            QVERIFY(rects[i].width() <= sizes[i].width());
            QVERIFY(qAbs(rects[i].width() / double(rects[i].height()) - sizes[i].width() / double(sizes[i].height())) < 0.08);
        }
        QVERIFY(Layout(layout) == Layout::Stack || !overlap(rects));
    }

    void edgesAreUsed()
    {
        const int gap = Arranger::Spacing;
        for (const QRect &rect : Arranger::arrange(Layout::Left, three, area)) {
            QCOMPARE(rect.left(), area.left() + gap);
        }
        for (const QRect &rect : Arranger::arrange(Layout::Right, three, area)) {
            QCOMPARE(rect.right(), area.right() - gap);
        }
        for (const QRect &rect : Arranger::arrange(Layout::Top, three, area)) {
            QCOMPARE(rect.top(), area.top() + gap);
        }
        for (const QRect &rect : Arranger::arrange(Layout::Bottom, three, area)) {
            QCOMPARE(rect.bottom(), area.bottom() - gap);
        }
    }

    void sizesAreKeptWhenThereIsRoom()
    {
        for (const Layout layout : {Layout::Left, Layout::Right, Layout::Top, Layout::Bottom, Layout::Grid, Layout::Stack}) {
            const QList<QRect> rects = Arranger::arrange(layout, three, area);
            for (int i = 0; i < 3; ++i) {
                QCOMPARE(rects[i].size(), three[i]);
            }
        }
    }

    void stackShowsAnEdgeOfEachOne()
    {
        const QList<QRect> rects = Arranger::arrange(Layout::Stack, {{400, 300}, {400, 300}, {400, 300}}, area);
        for (int i = 1; i < 3; ++i) {
            QVERIFY(rects[i].right() >= rects[i - 1].right() + Arranger::Spacing);
            QVERIFY(rects[i].bottom() >= rects[i - 1].bottom() + Arranger::Spacing);
        }
    }

    void nothingToArrange()
    {
        QVERIFY(Arranger::arrange(Layout::Grid, {}, area).isEmpty());
    }
};

QTEST_MAIN(TestArranger)
#include "test_arranger.moc"
