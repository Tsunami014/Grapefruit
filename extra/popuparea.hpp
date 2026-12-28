#pragma once
#include <QWidget>
#include <QEvent>
#include <QGuiApplication>
#include <QInputMethod>
#include <QScreen>

/// Keeps a popup covering the screen, with its contents over ref and above the keyboard
class PopupFitter : public QObject {
public:
    PopupFitter(QWidget* popup, QWidget* ref) : QObject(popup), popup(popup), ref(ref) {
        ref->installEventFilter(this);
        auto* im = QGuiApplication::inputMethod();
        connect(im, &QInputMethod::keyboardRectangleChanged, this, [this](){ fit(); });
        connect(im, &QInputMethod::visibleChanged, this, [this](){ fit(); });
        fit();
    }

protected:
    bool eventFilter(QObject*, QEvent* ev) override {
        if (ev->type() == QEvent::Resize || ev->type() == QEvent::Move) fit();
        return false;
    }

private:
    void fit() {
        const QScreen* screen = QGuiApplication::primaryScreen();
        const QRect geom = screen->geometry();
        QRect av(ref->mapToGlobal(QPoint(0, 0)), ref->size());

        const auto* im = QGuiApplication::inputMethod();
        qreal kbTop = im->keyboardRectangle().y();
#ifdef Q_OS_ANDROID
        kbTop /= screen->devicePixelRatio(); // physical pixels
#endif
        if (im->isVisible() && kbTop > 0) {
            const int top = ref->window()->mapToGlobal(QPoint(0, qRound(kbTop))).y();
            av.setBottom(qMin(av.bottom(), top - 1));
        }

        popup->setGeometry(geom);
        popup->setContentsMargins(av.left()-geom.left(), av.top()-geom.top(),
            geom.right()-av.right(), geom.bottom()-av.bottom());
    }

    QWidget* popup;
    QWidget* ref;
};
