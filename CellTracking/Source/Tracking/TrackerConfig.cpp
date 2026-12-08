#include "Tracking/TrackerConfig.h"

#include <algorithm>

namespace CellTracking
{

std::vector<TrackerConfigError> Validate(const TrackerConfig& config)
{
    std::vector<TrackerConfigError> errors;

    if (config.LoadRadius < 0)
    {
        errors.push_back(TrackerConfigError::NegativeLoadRadius);
    }
    // 음수인 불러오는 반경은 0으로 바로잡히므로 그 값과 비교한다. 바로잡기가 바꾸는 값은 모두 여기서 알린다.
    if (config.RetainRadius < std::max(config.LoadRadius, 0))
    {
        errors.push_back(TrackerConfigError::RetainSmallerThanLoad);
    }
    if (config.CheckInterval <= std::chrono::milliseconds::zero())
    {
        errors.push_back(TrackerConfigError::NonPositiveCheckInterval);
    }

    return errors;
}

TrackerConfig CorrectedConfig(const TrackerConfig& config)
{
    TrackerConfig corrected = config;
    corrected.LoadRadius = std::max(corrected.LoadRadius, 0);
    corrected.RetainRadius = std::max(corrected.RetainRadius, corrected.LoadRadius);
    corrected.CheckInterval = std::max(corrected.CheckInterval, std::chrono::milliseconds::zero());
    return corrected;
}

} // namespace CellTracking
