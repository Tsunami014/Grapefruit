#include "taskOverlay.hpp"
#include "game.hpp"
#include "base/taskload.hpp"
#include "base/quals.hpp"
#include "extra/itemopts.hpp"
#include "extra/drag.hpp"
#include "extra/date.hpp"
#include "extra/icon.hpp"
#include "wids/confirm.hpp"
#include "wids/movetask.hpp"
#include "wids/slider.hpp"
#include "wids/flow.hpp"
#include "font.hpp"
#include <QPainter>
#include <QMouseEvent>
#include <QBoxLayout>
#include <QApplication>
#include <QPushButton>
#include <QTextBlock>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>
#include <QAbstractTextDocumentLayout>

const QMargins innerMarg{44, 16, 44, 16};

void HlTxtEdit::paintEvent(QPaintEvent* event) {
    // Paint done backgrounds manually
    QPainter painter(viewport());
    QPointF offset(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
    QTextDocument* doc = document();

    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        if (!block.isVisible()) continue;
        if (!block.text().startsWith(donePref)) continue;

        QRectF r = doc->documentLayout()->blockBoundingRect(block).translated(offset);
        r.setLeft(0);
        r.setWidth(viewport()->width());
        painter.fillRect(r, MG->styls[Cols::SurfaceContainerHighestest]);
    }

    TxtEdit::paintEvent(event);
}

void HlTxtEdit::highlight() {
    QList<QTextEdit::ExtraSelection> sels;
    QTextDocument* doc = document();
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        QString line = block.text();
        bool done = line.startsWith(donePref);
        if (done) {
            {QTextEdit::ExtraSelection sel;
            sel.cursor = QTextCursor(block);
            sel.cursor.setPosition(block.position());
            sel.cursor.setPosition(block.position() + block.length() - 1, QTextCursor::KeepAnchor);
            sel.format.setForeground(MG->styls[Cols::OnSurfaceVariant]);
            sel.format.setProperty(QTextFormat::FullWidthSelection, true);
            sels << sel;}
            {QTextEdit::ExtraSelection sel;
            sel.cursor = QTextCursor(block);
            sel.cursor.setPosition(block.position() + donePref.length());
            sel.cursor.setPosition(block.position() + block.length() - 1, QTextCursor::KeepAnchor);
            sel.format.setFontStrikeOut(true);
            sels << sel;}
        }
        {auto m = timeRe.match(line);
        if (m.hasMatch()) {
            QTextEdit::ExtraSelection sel;
            sel.cursor = QTextCursor(block);
            sel.cursor.setPosition(block.position() + m.capturedStart(0));
            sel.cursor.setPosition(block.position() + m.capturedEnd(0), QTextCursor::KeepAnchor);
            if (done) {
                sel.format.setForeground(MG->styls[Cols::OnSurfaceVariant]);
                sel.format.setBackground(MG->styls[Cols::OutlineVariant]);
                sel.format.setFontStrikeOut(true);
            } else {
                sel.format.setForeground(MG->styls[Cols::OnPrimaryContainer]);
                sel.format.setBackground(MG->styls[Cols::PrimaryContainer]);
            }
            sels << sel;
        }}
        {auto m = dateRe.match(line);
        if (m.hasMatch()) {
            QChar sep = m.captured(2)[0];
            auto date = QDate::fromString(m.captured(1).replace(sep, "-"), "yyyy-MM-dd");

            QTextEdit::ExtraSelection sel;
            sel.cursor = QTextCursor(block);
            sel.cursor.setPosition(block.position() + m.capturedStart(0));
            sel.cursor.setPosition(block.position() + m.capturedEnd(0), QTextCursor::KeepAnchor);
            if (done) {
                sel.format.setForeground(MG->styls[Cols::OnSurfaceVariant]);
                sel.format.setBackground(MG->styls[Cols::OutlineVariant]);
                sel.format.setFontStrikeOut(true);
            } else if (!date.isValid()) {
                sel.format.setForeground(MG->styls[Cols::OnPurpleFixed]);
                sel.format.setBackground(MG->styls[Cols::PurpleFixed]);
            } else {
                int days2 = QDate::currentDate().daysTo(date);
                if (days2 < 0) {
                    sel.format.setForeground(MG->styls[Cols::OnRedFixed]);
                    sel.format.setBackground(MG->styls[Cols::RedFixed]);
                } else if (days2 <= 1) {
                    sel.format.setForeground(MG->styls[Cols::OnOrangeFixed]);
                    sel.format.setBackground(MG->styls[Cols::OrangeFixed]);
                } else if (days2 <= 7) {
                    sel.format.setForeground(MG->styls[Cols::OnYellowFixed]);
                    sel.format.setBackground(MG->styls[Cols::YellowFixed]);
                } else if (days2 <= 14) {
                    sel.format.setForeground(MG->styls[Cols::OnGreenFixed]);
                    sel.format.setBackground(MG->styls[Cols::GreenFixed]);
                } else {
                    sel.format.setForeground(MG->styls[Cols::OnBlueFixed]);
                    sel.format.setBackground(MG->styls[Cols::BlueFixed]);
                }
            }
            sels << sel;
        }}
    }
    setExtraSelections(sels);
}

QString labelTxt(QTextEdit* edit) {
    QTextCursor cur = edit->textCursor();
    if (cur.isNull()) return "";
    QTextBlock block = cur.block();
    QString line = block.text();

    QStringList out;
    bool done = line.startsWith(donePref);
    if (done) out += "completed";

    {auto m = timeRe.match(line);
    if (m.hasMatch()) {
        out += QString(done? "spent" : "will take") + " " + strTime(parseStrTime(m.captured(1)));
    }}

    {auto m = dateRe.match(line);
    if (m.hasMatch()) {
        QChar sep = m.captured(2)[0];
        auto date = QDate::fromString(m.captured(1).replace(sep, "-"), "yyyy-MM-dd");
        if (date.isValid()) {
            QString pref = QDate::currentDate().daysTo(date) < 0 ? "was ":"";
            out += pref+"due "+parseDate(date);
        } else {
            out += "invalid date";
        }
    }}

    QString end = out.join(", ");
    if (end.isEmpty()) return "No info on this item";
    return end.at(0).toUpper()+end.sliced(1);
}


TaskOverlay::TaskOverlay(
        std::shared_ptr<Task> task,
        std::function<void()> ondeath,
        QWidget* ref, QWidget* parent
        ) : QWidget(parent), task(task), ondeath(ondeath), ref(ref) {
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0,0,0,0);

    auto* mlay = new QVBoxLayout();
    mlay->setContentsMargins(innerMarg + QMargins(16, 16, 16, 16));
    mlay->setSpacing(8);
        auto* sl1wid = new QWidget(this);
        sl1wid->setContentsMargins(0,0,0,0);
        mlay->addWidget(sl1wid);
        parts.push_back(sl1wid);
        auto* sublay1 = new QHBoxLayout(sl1wid);
        sublay1->setSpacing(12);
            titl = new QLineEdit(task->name, sl1wid);
            titl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            resizeFont(titl, 1.3);
            sublay1->addWidget(titl, Qt::AlignVCenter);

            {auto mov = new QPushButton(this);
            topparts.push_back(mov);
            ColGroups::setGrp(mov, ColGroups::PrimaryContainer);
            setColIco(mov, ":/assets/UI/move.svg");
            mov->setIconSize(QSize(32, 30));
            mov->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
            connect(mov, &QPushButton::clicked, sl1wid, [=](){
                setVisible(false);
                QTimer::singleShot(0, parent, [=]() {
                    bool movd = moveTask(parent, task);
                    setVisible(true);
                    if (movd) ondeath();
                });
            });
            sublay1->addWidget(mov, Qt::AlignVCenter);}
            {auto bin = new QPushButton(this);
            topparts.push_back(bin);
            ColGroups::setGrp(bin, ColGroups::ErrorContainer);
            setColIco(bin, ":/assets/UI/bin.svg");
            bin->setIconSize(QSize(32, 30));
            bin->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
            connect(bin, &QPushButton::clicked, sl1wid, [=](){
                QString nam = task->name;
                setVisible(false);
                QTimer::singleShot(0, parent, [=]() {
                    if (!task->isNew() && confirm(parent,
                          "Are you sure you want to delete the task '" + nam + "'?",
                          Conf_YESNO) != QDialogButtonBox::YesRole) {
                        setVisible(true);
                        return;
                    }
                    removeTask(task);
                    deleteLater();
                    ondeath();
                });
            });
            sublay1->addWidget(bin, Qt::AlignVCenter);}
        auto* sl2wid = new QWidget(this);
        sl2wid->setContentsMargins(0,0,0,0);
        parts.push_back(sl2wid);
        mlay->addWidget(sl2wid);
        auto* sublay2 = new QVBoxLayout(sl2wid);
            {auto* txt = new QLabel("Importance:", sl2wid);
            resizeFont(txt, 1.2);
            sublay2->addWidget(txt);}

            auto* subsublay2 = new QHBoxLayout();
            sublay2->addLayout(subsublay2);
            {auto* txt = new QLabel("!", sl2wid);
            subsublay2->addWidget(txt);}
            auto* slider = new Slidr(Qt::Horizontal, sl2wid);
            slider->setTickInterval(1);
            slider->setTickPosition(QSlider::TicksBelow);
            slider->setMaximum(5);
            slider->setMinimum(1);
            slider->setValue(task->import);
            subsublay2->addWidget(slider);
            {auto* txt = new QLabel("!!!!!", sl2wid);
            subsublay2->addWidget(txt);}

        midwid = new QWidget(this);
        midwid->setContentsMargins(0,0,0,0);
        mlay->addWidget(midwid, 2);
        auto* midlay = new QHBoxLayout(midwid);
        midlay->setContentsMargins(0,0,0,0);
            goalsWid = new QWidget(this);
            goalsWid->setContentsMargins(0,0,0,0);
            midlay->addWidget(goalsWid);
            auto* goalsLay = new QVBoxLayout(goalsWid);
                {auto* labl = new QLabel("Goals:", goalsWid);
                resizeFont(labl, 1.2);
                goalsLay->addWidget(labl);}

                goals = new TxtEdit(task->getGoals(), goalsWid);
                goalsLay->addWidget(goals);
            qualsWid = new QWidget(this);
            qualsWid->setContentsMargins(0,0,0,0);
            midlay->addWidget(qualsWid);
            auto* qualsLay = new QVBoxLayout(qualsWid);
                {auto* labl = new QLabel("Qualities:", qualsWid);
                resizeFont(labl, 1.2);
                qualsLay->addWidget(labl);}

                quals = new QualityEdit(task->quals, qualsWid);
                qualsLay->addWidget(quals);

        editWid = new QWidget(this);
        editWid->setContentsMargins(0,0,0,0);
        mlay->addWidget(editWid, 3);
        auto* editLay = new QVBoxLayout(editWid);
            {auto* labl = new QLabel("Task items:", editWid);
            resizeFont(labl, 1.2);
            editLay->addWidget(labl);}

            edit = new HlTxtEdit(task->getItems(), editWid);
            edit->highlight();
            editLay->addWidget(edit);
    lay->addLayout(mlay);

    bbar = new QWidget(this);
    bbar->setObjectName("botbar");
    lay->addWidget(bbar);
    new QVBoxLayout(bbar);
    generateBot();

    connect(qApp, &QApplication::focusChanged, this, [=](QWidget* old, QWidget* now){
        if (!window()->isActiveWindow()) return;
        if (!isAncestorOf(old) && !isAncestorOf(now)) return;
        generateBot();
    });
    connect(edit, &QTextEdit::textChanged, [=](){
        task->setItems(edit->toPlainText());
        edit->highlight();
        saveTasks();
    });
    connect(goals, &QTextEdit::textChanged, [=](){
        task->setGoals(goals->toPlainText());
        saveTasks();
    });
    connect(quals, &QTextEdit::textChanged, [=](){
        task->quals = quals->getWords();
        saveTasks();
    });
    connect(titl, &QLineEdit::textChanged, [=](){
        task->name = titl->text().trimmed();
        saveTasks();
        updateBot();
    });
    connect(titl, &QLineEdit::returnPressed, [=](){ titl->clearFocus(); });
    connect(slider, &QSlider::sliderMoved, [=](int val){
        task->import = val;
        saveTasks();
        updateBot();
    });

    setSze();
    if (parent) parent->installEventFilter(this);
    else qApp->installEventFilter(this);
}

bool TaskOverlay::eventFilter(QObject* watched, QEvent* event) {
    if (watched == parent() && event->type() == QEvent::Resize) {
        setSze();
    }
    return QWidget::eventFilter(watched, event);
}
void TaskOverlay::setSze() {
    auto geom = QGuiApplication::primaryScreen()->geometry();
    QRect av(ref->mapToGlobal(QPoint(0, 0)), ref->size());
    setGeometry(geom);
    setContentsMargins(
        av.left()-geom.left(),
        av.top()-geom.top(),
        geom.right()-av.right(),
        geom.bottom()-av.bottom()
    );
}

void clearlay(QLayout* lay) {
    QLayoutItem* item;
    while ((item = lay->takeAt(0)) != nullptr) {
        if (auto* w = item->widget()) w->deleteLater();
        if (auto* l = item->layout()) {
            clearlay(l);
            l->deleteLater();
        }
        delete item;
    }
}
void TaskOverlay::generateBot() {
    auto* blay = qobject_cast<QBoxLayout*>(bbar->layout());
    clearlay(blay);

    // Save last scroll's position
    if (botScrl != nullptr) {
        scrolls[static_cast<int>(section)] = botScrl->value();
    }
    botScrl = nullptr;

    bool isedit = edit->hasFocus() || showingDate;
    bool nofocus = !(isedit || goals->hasFocus() || quals->hasFocus());

    section = nofocus ? BotSection::Overview
            : isedit  ? BotSection::Edit
            : quals->hasFocus() ? BotSection::Quals
            : BotSection::Goals;

    if (isedit) {
        auto labl = new QLabel(bbar);
        labl->setFocusPolicy(Qt::NoFocus);
        labl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        labl->setAlignment(Qt::AlignCenter);
        labl->setWordWrap(true);
        auto setLablTxt = [=](){ labl->setText(labelTxt(edit)); };
        labl->connect(edit, &QTextEdit::cursorPositionChanged, labl, setLablTxt);
        QTimer::singleShot(0, labl, setLablTxt);
        blay->addWidget(labl);
    }

    auto* scrl = new QScrollArea(bbar);
    botScrl = scrl->horizontalScrollBar();
    scrl->setFrameShape(QFrame::NoFrame);
    scrl->setFocusPolicy(Qt::NoFocus);
    scrl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    scrl->setProperty("bg", true);

    scrl->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrl->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrl->horizontalScrollBar()->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    scrl->horizontalScrollBar()->setFocusPolicy(Qt::NoFocus);
    scrl->setWidgetResizable(true);
    blay->addWidget(scrl);

    auto* drag = new DragScroll(scrl->viewport(), scrl->horizontalScrollBar());
    QWidget* bitsWid;
    if (nofocus) {
        tbtxt = new QLabel(task->bottom(), bbar);
        tbtxt->setAlignment(Qt::AlignCenter);
        tbtxt->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        tbtxt->setContentsMargins(8,8,8,4);
        bitsWid = tbtxt;
        drag->installOn(tbtxt);
    } else if (quals->hasFocus()) {
        auto* container = new FlowContainer(bbar);
        bitsWid = container;
        auto* bflow = new FlowLayout(container, -1, 16, 16);
        bflow->vertical(2);

        // Create the buttons!
        auto qs = qualities();
        for (auto it = qs.cbegin(); it != qs.cend(); ++it) {
            QString nam = it.key();
            auto btn = new QPushButton(nam, bbar);
            resizeFont(btn, 1.3);
            ColGroups::setGrp(btn, it.value().fact? ColGroups::PrimaryContainer : ColGroups::TertiaryContainer);
            btn->setFocusPolicy(Qt::NoFocus);
            connect(btn, &QPushButton::clicked, quals, [=](){ quals->toggleWord(nam); });
            bflow->addWidget(btn);
        }

        // Calculate sizes! (both width AND height)
        bflow->activate();
        QSize natural = bflow->lastSize();
        container->setMinimumWidth(natural.width());
        container->setFixedHeight(natural.height());
        container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        int sb = scrl->horizontalScrollBar()->sizeHint().height();
        scrl->setFixedHeight(bflow->lastSize().height() + sb);
        drag->installOn(bflow);
    } else {
        bitsWid = new QWidget(bbar);
        auto* bits = new QHBoxLayout(bitsWid);
        bits->setContentsMargins(8,6,8,6);
        bits->setSpacing(8);

        bits->setSizeConstraint(QLayout::SetMinimumSize);
        GenerateOpts(bitsWid, bits, isedit? edit : goals, isedit);
        bitsWid->adjustSize();

        int sb = scrl->horizontalScrollBar()->sizeHint().height();
        scrl->setFixedHeight(bitsWid->rect().height() + sb);
        drag->installOn(bits);
    }
    bitsWid->setProperty("bg", true);
    scrl->setWidget(bitsWid);

    if (nofocus) {
        for (auto* w : parts) w->show();
        editWid->show(); midwid->show();
        qualsWid->show(); goalsWid->show();

        // Update the text edits from formatting
        edit->setPlainText(task->getItems());
        edit->highlight();
        goals->setPlainText(task->getGoals());
    } else {
        for (auto* w : parts) w->hide();
        if (isedit) {
            editWid->show(); midwid->hide();
        } else {
            editWid->hide(); midwid->show();
            if (goals->hasFocus()) {
                qualsWid->hide(); goalsWid->show();
            } else {
                qualsWid->show(); goalsWid->hide();
            }
        }
    }

    // Restore this scroll's position
    int restore = scrolls[static_cast<int>(section)];
    QTimer::singleShot(0, scrl, [this, restore](){
        botScrl->setValue(restore);
    });

    // Hide/show some top bar elements depending on if the title is selected or not
    if (titl->hasFocus()) {
        for (auto* w : topparts) w->hide();
    } else {
        for (auto* w : topparts) w->show();
    }

    bbar->layout()->activate();
    update();
}
void TaskOverlay::updateBot() {
    if (tbtxt) tbtxt->setText(task->bottom());
}


inline QMargins TaskOverlay::totMargin() {
    return innerMarg + QMargins(0,0,0,bbar->rect().height());
}

void TaskOverlay::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Back) {
        if (QGuiApplication::inputMethod()->isVisible()) {
            QGuiApplication::inputMethod()->hide();
        } else { deleteLater(); }
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}
void TaskOverlay::mousePressEvent(QMouseEvent* event) {
    auto point = event->position().toPoint();
    auto r = contentsRect();
    if (point.y() > r.bottom() - bbar->rect().height()) { event->ignore(); return; }

    if (!r.marginsRemoved(totMargin()).contains(point)) {
        bool del = true;
        if (QGuiApplication::inputMethod()->isVisible()) {
            QGuiApplication::inputMethod()->hide();
            del = false;
        }
        if (QWidget* focus = QApplication::focusWidget(); focus && isAncestorOf(focus)) {
            focus->clearFocus();
            del = false;
        }
        if (del) deleteLater();
        event->accept();
        return;
    }
    QWidget* wid = QApplication::widgetAt(mapToGlobal(point));
    if (qobject_cast<QTextEdit*>(wid)) { event->ignore(); }
    else if (QWidget* focus = QApplication::focusWidget()) { focus->clearFocus(); }
}

void TaskOverlay::paintEvent(QPaintEvent* event) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(125, 125, 125, 125));
    const int bbot = bbar->geometry().bottom();
    painter.fillRect(QRect(0, bbot, width(), height() - bbot),
                     MG->styls[Cols::SurfaceContainerLow]);
    painter.setPen(Qt::NoPen);
    painter.setBrush(MG->styls[Cols::SurfaceContainer]);
    painter.drawRoundedRect(contentsRect().marginsRemoved(totMargin()), 16, 16);
}
