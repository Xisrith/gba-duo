package com.khumam.gbaduo.net

/** A web answer: a value, or why there isn't one. */
sealed interface Fetch<out T> {
    data class Ok<T>(val value: T) : Fetch<T>
    data class Failed(val reason: Reason, val detail: String? = null) : Fetch<Nothing>
    enum class Reason { OFFLINE, DOWNLOAD_FAILED, TOO_BIG, BAD_CHECKSUM, UNSUPPORTED_CATALOG, INSTALL_FAILED }
}
