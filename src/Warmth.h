#pragma once

namespace HW::Warmth
{
    void Detect();             // after data load: SMI present? vanilla fallback global?
    void Restore(bool a_entry); // warm the player now
    const char* Backend();
}
