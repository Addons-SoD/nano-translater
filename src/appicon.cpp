#include "appicon.h"

#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>

namespace {

QFont iconFont(int pixelSize)
{
    QFont font;
    font.setFamilies({QStringLiteral("Microsoft YaHei UI"),
                      QStringLiteral("Microsoft YaHei"),
                      QStringLiteral("Segoe UI")});
    font.setPixelSize(pixelSize);
    font.setBold(true);
    return font;
}

} // namespace

QIcon nanoAppIcon()
{
    QIcon icon;
    const int sizes[] = {16, 24, 32, 48, 64, 128};
    for (const int size : sizes) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);

        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::TextAntialiasing, true);

        QLinearGradient gradient(0, 0, 0, size);
        gradient.setColorAt(0.0, QColor(108, 182, 255));
        gradient.setColorAt(1.0, QColor(32, 102, 232));
        painter.setPen(Qt::NoPen);
        painter.setBrush(gradient);
        painter.drawEllipse(QRectF(0.5, 0.5, size - 1.0, size - 1.0));

        painter.setFont(iconFont(qRound(size * 0.46)));
        painter.setPen(QColor(255, 255, 255));
        painter.drawText(QRect(0, 0, size, size), Qt::AlignCenter, QStringLiteral("译"));
        painter.end();

        icon.addPixmap(pixmap);
    }
    return icon;
}
