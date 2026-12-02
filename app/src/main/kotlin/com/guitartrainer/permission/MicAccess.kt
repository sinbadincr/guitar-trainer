package com.guitartrainer.permission

/** What the app knows about microphone access (FR-001, FR-002). */
enum class MicAccess {
    Granted,

    /** Not granted yet, or denied once; the system prompt can still be shown. */
    Denied,

    /** Denied and the system will no longer prompt; only app settings can grant it. */
    PermanentlyDenied,
}
