#pragma once

#include <functional>

namespace iconsequence {

/// Lets a long job, such as an export, report progress and be cancelled.
/// Both functions are called on the thread that runs the job. Either may be left empty.
struct JobControl {
    std::function<void(double fractionDone)> onProgress; ///< From 0 to 1.
    std::function<bool()> shouldCancel;

    void report(double fractionDone) const
    {
        if (onProgress)
            onProgress(fractionDone);
    }

    bool cancelled() const { return shouldCancel && shouldCancel(); }
};

} // namespace iconsequence
