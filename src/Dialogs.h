// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Gniewek and PairPaint contributors

#pragma once

#include "Document.h"

#include <QColor>
#include <QDialog>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFontComboBox;
class QGroupBox;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class NewImageDialog : public QDialog {
    Q_OBJECT
public:
    NewImageDialog(const QColor &fg, const QColor &bg, const QSize &initial, QWidget *parent = nullptr);
    QSize imageSize() const;
    QColor background() const;

private:
    QComboBox *m_preset;
    QSpinBox *m_width;
    QSpinBox *m_height;
    QComboBox *m_background;
    QColor m_fg, m_bg;
};

// Used for both Image Size (scales) and Canvas Size (adds/removes border, with an anchor).
class SizeDialog : public QDialog {
    Q_OBJECT
public:
    SizeDialog(const QString &title, const QSize &current, bool canvasMode, QWidget *parent = nullptr);
    QSize newSize() const;
    QPoint offset() const;  // canvas mode: where the old image lands in the new canvas

private:
    QSize m_current;
    QSpinBox *m_width;
    QSpinBox *m_height;
    QCheckBox *m_keepAspect = nullptr;
    QButtonGroup *m_anchor = nullptr;
};

// Export As options: the size of the exported copy (as a percentage or in pixels, always in
// proportion) and, for JPEG and WebP, the quality.
class ExportDialog : public QDialog {
    Q_OBJECT
public:
    ExportDialog(const QSize &current, bool withQuality, int quality, QWidget *parent = nullptr);
    QSize exportSize() const;
    int quality() const;  // 0 when the format has no quality setting

private:
    void setScale(double percent, QSpinBox *except);

    QSize m_current;
    QDoubleSpinBox *m_scale;
    QSpinBox *m_width;
    QSpinBox *m_height;
    QSpinBox *m_quality = nullptr;
};

// Creates or edits the text of a text layer.
class TextDialog : public QDialog {
    Q_OBJECT
public:
    explicit TextDialog(const TextData &initial, QWidget *parent = nullptr);
    TextData data() const;

    // Opens the dialog for an existing text layer and applies the result (undoable).
    static void editLayer(Document *doc, int index, QWidget *parent);

private:
    void updateColorButton();

    TextData m_initial;
    QColor m_color;
    QPlainTextEdit *m_edit;
    QFontComboBox *m_font;
    QSpinBox *m_size;
    QCheckBox *m_bold;
    QCheckBox *m_italic;
    QCheckBox *m_antialias;
    QPushButton *m_colorButton;
};

// Edits a layer's effects with a live preview; OK makes one undo step.
class LayerStyleDialog : public QDialog {
    Q_OBJECT
public:
    LayerStyleDialog(Document *doc, int layer, QWidget *parent = nullptr);
    void done(int result) override;

private:
    LayerStyle current() const;
    void preview();

    Document *m_doc;
    int m_layer;
    DocState m_before;
    LayerStyle m_original;
    QColor m_shadowColor, m_glowColor, m_strokeColor;
    QGroupBox *m_shadow, *m_glow, *m_stroke;
    QSpinBox *m_shadowOpacity, *m_shadowAngle, *m_shadowDistance, *m_shadowSize;
    QSpinBox *m_glowOpacity, *m_glowSize;
    QSpinBox *m_strokeOpacity, *m_strokeSize;
};
