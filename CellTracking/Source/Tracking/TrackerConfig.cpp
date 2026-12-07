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
    if (config.RetainRadius < config.LoadRadius)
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
