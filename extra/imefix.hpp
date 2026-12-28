#pragma once
#include <QObject>
#include <QInputMethodEvent>
#include <QTextEdit>
#include <QTextBlock>
#include <QTextLayout>
#include <QLineEdit>

/// Makes an "insert nothing" from the keyboard delete the selection
class ImeDeleteFix : public QObject {
public:
    using QObject::QObject;
protected:
    bool eventFilter(QObject* obj, QEvent* ev) override {
        if (ev->type() != QEvent::InputMethod) return false;
        auto* e = static_cast<QInputMethodEvent*>(ev);
        if (!e->commitString().isEmpty() || !e->preeditString().isEmpty()
                || e->replacementLength() != 0 || !e->attributes().isEmpty()) {
            return false;
        }

        if (auto* te = qobject_cast<QTextEdit*>(obj); te && !te->isReadOnly()) {
            QTextCursor cur = te->textCursor();
            if (cur.hasSelection() && cur.block().layout()->preeditAreaText().isEmpty()) {
                cur.removeSelectedText();
                te->setTextCursor(cur);
                return true;
            }
        } else if (auto* le = qobject_cast<QLineEdit*>(obj); le && !le->isReadOnly()) {
            if (le->hasSelectedText()) {
                le->del();
                return true;
            }
        }
        return false;
    }
};
