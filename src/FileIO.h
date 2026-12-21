// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Peter Gniewek and PairPaint contributors

#pragma once

#include <QSize>
#include <QString>

class Document;
struct DocState;

namespace FileIO {

QString openFilter();
QString saveFilter();    // the layered formats: project and PSD (flat images are exported)
QString exportFilter();  // flat image formats only

bool isProjectFile(const QString &path);
bool isPsdFile(const QString &path);
bool isLayeredFormat(const QString &path);  // .pairpaint or .psd
bool isFlatImageFile(const QString &path);  // a format Export writes: .png, .jpg, .webp, ...
// Saves in the format given by the file extension (layered or flattened).
bool save(const Document *doc, const QString &path, QString *error, QString *warning);
// `warning` (optional) receives notes about content that couldn't be fully reproduced.
Document *load(const QString &path, QString *error, QString *warning = nullptr);
bool saveProject(const Document *doc, const QString &path, QString *error);
// The same from a snapshot of a document; safe to call from another thread (autosave).
bool saveProjectState(const DocState &state, const QString &path, QString *error);
// `quality` (1..100) is for JPEG and WebP; 0 uses 92. A valid `size` other than the document's
// scales the exported copy (the document itself is left as it is).
bool exportImage(const Document *doc, const QString &path, QString *error, int quality = 0, QSize size = {});
// Whether a file name's format has a quality setting (lossy compression).
bool hasQuality(const QString &path);

// Largest image (in pixels) the readers accept; damaged files can claim absurd sizes.
qint64 maxImagePixels();
void setMaxImagePixels(qint64 pixels);  // tests and the fuzzer lower it
QString tooLargeMessage(qint64 width, qint64 height);
// Every layer is a full-size image, so a file's layers together are limited too.
qint64 maxTotalPixels();

// Counts the full-size images a reader allocates; take() throws a message past the limit.
class PixelBudget {
public:
    void take(qint64 pixels);

private:
    qint64 m_used = 0;
};

} // namespace FileIO
