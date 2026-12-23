#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if !defined(__ANDROID__) && !(defined(__APPLE__) && defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)

#include <huxerui/googlemap.h>

namespace huxerui::googlemap {

bool IsSupported() noexcept {
  return false;
}

void Install(ApplicationContext&) {}

} // namespace huxerui::googlemap

#endif
