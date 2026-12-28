#pragma once

namespace iconsequence {

struct AppContext;

// Call it before the app gets another skin. `then` is called at once, or, when somebody would lose changes in their own
// skin, after they have saved it or said that they do not want it.
void beforeLeavingSkin(AppContext&, std::function<void()> then);

} // namespace iconsequence
