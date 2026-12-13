// uihelpers.h - small builders for the layout shared by all dialogs (rounded "cards" with a bold title, the row of
// buttons at the bottom).
#pragma once
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPushButton>

namespace UiH {

// a rounded group box; the layout gets no margins of its own (the style sheet pads the box)
inline QGroupBox *card(const QString &title, QLayout *layout)
{
    QGroupBox *g = new QGroupBox(title);
    layout->setContentsMargins(0, 0, 0, 0);
    g->setLayout(layout);
    return g;
}

// the buttons at the bottom of a dialog: [stretch] [Cancel] [OK]; OK is the default button
inline QHBoxLayout *buttons(QDialog *d, const QString &okText, const QString &cancelText, QPushButton **okOut = nullptr, QPushButton **cancelOut = nullptr)
{
    QHBoxLayout *row = new QHBoxLayout;
    row->addStretch(1);
    QPushButton *cancel = nullptr;
    if (!cancelText.isEmpty()) {
        cancel = new QPushButton(cancelText, d);
        QObject::connect(cancel, &QPushButton::clicked, d, &QDialog::reject);
        row->addWidget(cancel);
    }
    QPushButton *ok = new QPushButton(okText, d);
    ok->setDefault(true);
    QObject::connect(ok, &QPushButton::clicked, d, &QDialog::accept);
    row->addWidget(ok);
    if (okOut)
        *okOut = ok;
    if (cancelOut)
        *cancelOut = cancel;
    return row;
}

}	// namespace UiH
