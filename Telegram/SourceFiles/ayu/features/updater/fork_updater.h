#pragma once

namespace AyuFeatures::ForkUpdater {

void init();
[[nodiscard]] rpl::producer<QString> statusText();
void buttonClicked();

} // namespace AyuFeatures::ForkUpdater
