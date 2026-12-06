#include "Tracking/TrackerConfig.h"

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

} // namespace CellTracking
