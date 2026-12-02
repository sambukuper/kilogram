// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayu/ui/components/mascot_widget.h"

#include "ayu/ui/ayu_logo.h"
#include "styles/style_ayu_styles.h"
#include "ui/painter.h"

MascotWidget::MascotWidget(QWidget *parent)
	: RpWidget(parent) {
}

int MascotWidget::resizeGetHeight(int newWidth) {
	return st::mascotImageSize;
}

void MascotWidget::paintEvent(QPaintEvent *e) {
	Painter p(this);

	const auto image = AyuAssets::mascotImage();
	if (image.isNull()) {
		return;
	}

	const auto size = st::mascotImageSize;
	PainterHighQualityEnabler hq(p);
	p.drawImage(
		QRect((width() - size) / 2, 0, size, size),
		image);
}
