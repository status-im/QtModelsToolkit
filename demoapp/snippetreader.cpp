#include "snippetreader.h"

#include <QFile>
#include <QTextStream>

#include <algorithm>

namespace {

QString withoutIndentation(const QStringList& lines)
{
    qsizetype indentation = -1;

    for (const auto& line : lines) {
        const auto it = std::find_if(line.cbegin(), line.cend(),
                                     [](QChar c) { return !c.isSpace(); });

        if (it == line.cend())
            continue;

        const qsizetype current = std::distance(line.cbegin(), it);
        indentation = indentation == -1 ? current
                                        : std::min(indentation, current);
    }

    QStringList result;

    for (const auto& line : lines)
        result << line.mid(std::max<qsizetype>(indentation, 0));

    return result.join(QLatin1Char('\n'));
}

} // unnamed namespace

QString SnippetReader::read(const QUrl& url) const
{
    if (url.scheme() != QStringLiteral("qrc"))
        return {};

    QFile file(QLatin1Char(':') + url.path());

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};

    QTextStream stream(&file);
    QStringList snippets;
    QStringList lines;
    bool inside = false;

    while (!stream.atEnd()) {
        const auto line = stream.readLine();

        if (line.trimmed() == QStringLiteral("//! [snippet]")) {
            if (inside)
                snippets << withoutIndentation(lines);

            lines.clear();
            inside = !inside;
        } else if (inside) {
            lines << line;
        }
    }

    return snippets.join(QStringLiteral("\n\n"));
}
