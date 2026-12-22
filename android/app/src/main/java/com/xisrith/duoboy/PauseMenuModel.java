package com.xisrith.duoboy;

import java.time.Instant;
import java.time.LocalDate;
import java.time.ZoneId;
import java.time.ZonedDateTime;
import java.time.format.DateTimeFormatter;
import java.util.Locale;

/**
 * State and formatting logic for the in-game pause menu, kept free of Android view dependencies so it can be verified
 * directly on the JVM.
 */
final class PauseMenuModel {
    enum Action {
        RESUME("Resume"),
        SAVE_STATE("Save state"),
        LOAD_STATE("Load state"),
        FAST_FORWARD("Fast-forward speed"),
        QUIT("Quit");

        final String label;

        Action(String label) {
            this.label = label;
        }
    }

    enum StatusTone {
        NONE,
        INFO,
        SUCCESS,
        ERROR
    }

    static final int MIN_FAST_SPEED = 2;
    static final int MAX_FAST_SPEED = 4;
    static final int DEFAULT_FAST_SPEED = 4;

    private int selected;
    private int fastSpeed;
    private boolean hasState;
    private long stateLastModifiedMs;
    private String statusText = "";
    private StatusTone statusTone = StatusTone.NONE;

    PauseMenuModel() {
        this(DEFAULT_FAST_SPEED);
    }

    PauseMenuModel(int initialFastSpeed) {
        this.fastSpeed = sanitizeFastSpeed(initialFastSpeed);
    }

    static int sanitizeFastSpeed(int speed) {
        return speed >= MIN_FAST_SPEED && speed <= MAX_FAST_SPEED ? speed : DEFAULT_FAST_SPEED;
    }

    /** Resets cursor and status banner when opening the pause menu, refreshing save-state availability. */
    void open(boolean hasState, long stateLastModifiedMs) {
        this.selected = 0;
        this.hasState = hasState;
        this.stateLastModifiedMs = hasState ? stateLastModifiedMs : 0L;
        this.statusText = "";
        this.statusTone = StatusTone.NONE;
    }

    void move(int delta) {
        int count = Action.values().length;
        selected = Math.floorMod(selected + delta, count);
        statusText = "";
        statusTone = StatusTone.NONE;
    }

    int selectedIndex() {
        return selected;
    }

    Action selectedAction() {
        return Action.values()[selected];
    }

    int fastSpeed() {
        return fastSpeed;
    }

    String fastSpeedLabel() {
        return fastSpeed + "x";
    }

    /** Cycles fast-forward speed across 2x, 3x, 4x inline and updates the status banner. */
    int cycleFastSpeed(int delta) {
        int span = MAX_FAST_SPEED - MIN_FAST_SPEED + 1;
        fastSpeed = MIN_FAST_SPEED + Math.floorMod((fastSpeed - MIN_FAST_SPEED) + delta, span);
        statusText = "Fast-forward " + fastSpeed + "x (hold R2)";
        statusTone = StatusTone.INFO;
        return fastSpeed;
    }

    boolean isLoadEnabled() {
        return hasState;
    }

    String loadSubtitle(long nowMs, ZoneId zone, Locale locale) {
        if (!hasState) {
            return "No saved state";
        }
        String formatted = formatTimestamp(stateLastModifiedMs, nowMs, zone, locale);
        return formatted.isEmpty() ? "Saved" : formatted;
    }

    void onSaveResult(boolean ok, boolean hasStateAfter, long lastModifiedAfter) {
        if (ok) {
            this.hasState = hasStateAfter;
            this.stateLastModifiedMs = hasStateAfter ? lastModifiedAfter : 0L;
            this.statusText = "State saved";
            this.statusTone = StatusTone.SUCCESS;
        } else {
            this.statusText = "Could not save state";
            this.statusTone = StatusTone.ERROR;
        }
    }

    void onLoadAttempt(boolean stateExists, boolean ok) {
        if (!stateExists) {
            this.hasState = false;
            this.stateLastModifiedMs = 0L;
            this.statusText = "No saved state";
            this.statusTone = StatusTone.INFO;
        } else if (ok) {
            this.statusText = "State loaded";
            this.statusTone = StatusTone.SUCCESS;
        } else {
            this.statusText = "Could not load state";
            this.statusTone = StatusTone.ERROR;
        }
    }

    String statusText() {
        return statusText;
    }

    StatusTone statusTone() {
        return statusTone;
    }

    /** Strips a trailing extension (e.g. {@code .gba}) from a ROM file name for display in the menu title. */
    static String gameTitle(String romFileName) {
        if (romFileName == null || romFileName.isEmpty()) {
            return "";
        }
        int dot = romFileName.lastIndexOf('.');
        return dot > 0 ? romFileName.substring(0, dot) : romFileName;
    }

    /** Formats a save-state modification timestamp relative to {@code nowMs}. */
    static String formatTimestamp(long lastModifiedMs, long nowMs, ZoneId zone, Locale locale) {
        if (lastModifiedMs <= 0L) {
            return "";
        }
        ZonedDateTime saved = Instant.ofEpochMilli(lastModifiedMs).atZone(zone);
        ZonedDateTime now = Instant.ofEpochMilli(nowMs).atZone(zone);
        LocalDate savedDate = saved.toLocalDate();
        LocalDate today = now.toLocalDate();

        DateTimeFormatter timeFmt = DateTimeFormatter.ofPattern("h:mm a", locale);
        if (savedDate.equals(today)) {
            return "Today " + timeFmt.format(saved);
        }
        if (savedDate.equals(today.minusDays(1))) {
            return "Yesterday " + timeFmt.format(saved);
        }
        if (savedDate.getYear() == today.getYear()) {
            return DateTimeFormatter.ofPattern("MMM d, h:mm a", locale).format(saved);
        }
        return DateTimeFormatter.ofPattern("MMM d, yyyy", locale).format(saved);
    }
}
