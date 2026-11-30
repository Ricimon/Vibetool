#pragma once

#include <QImage>
#include <QString>

// Decodes the formats this Qt installation cannot open on its own — WebP and AVIF,
// for which Qt ships no reader. Returns a null image if the path does not name
// one of those formats, or the file cannot be read/decoded.
QImage decodeForeignImage(const QString &path);
