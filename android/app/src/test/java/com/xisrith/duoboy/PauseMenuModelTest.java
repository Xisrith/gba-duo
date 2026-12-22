package com.xisrith.duoboy;

import java.time.ZoneId;
import java.time.ZonedDateTime;
import java.util.Locale;

/**
 * Pure JVM tests for {@link PauseMenuModel}.
 * Run with: javac + java (zero external dependencies, matching the thin APK design).
 */
public final class PauseMenuModelTest {
    private static final ZoneId ZONE = ZoneId.of("America/Chicago");
    private static final Locale LOCALE = Locale.US;

    private static int passed;

    public static void main(String[] args) {
        testGameTitle();
        testOpenResetsSelectionAndStatus();
        testNavigationWrapsAcrossFiveItems();
        testLoadStateDisabledWhenMissing();
        testLoadStateTimestampFormatting();
        testFastForwardCyclesInline();
        testFastForwardRestoresAndSanitizesSavedSpeed();
        testSaveStateUpdatesLoadStateAndBanner();
        testLoadStateBannerOutcomes();
        System.out.println("PauseMenuModelTest: " + passed + " assertions passed.");
    }

    private static void testGameTitle() {
        assertEquals("Pokemon - FireRed Version (USA, Europe) (Rev 1)",
                PauseMenuModel.gameTitle("Pokemon - FireRed Version (USA, Europe) (Rev 1).gba"),
                "strips .gba extension");
        assertEquals("Pokemon Emerald",
                PauseMenuModel.gameTitle("Pokemon Emerald.GBA"),
                "strips uppercase .GBA extension");
        assertEquals("v1.2.3 Hack",
                PauseMenuModel.gameTitle("v1.2.3 Hack.gba"),
                "preserves interior dots");
        assertEquals("NoExtension",
                PauseMenuModel.gameTitle("NoExtension"),
                "keeps name without extension");
    }

    private static void testOpenResetsSelectionAndStatus() {
        PauseMenuModel model = new PauseMenuModel();
        model.move(2);
        model.cycleFastSpeed(1);
        assertEquals(PauseMenuModel.StatusTone.INFO, model.statusTone(), "status set before reopen");

        model.open(true, 1_700_000_000_000L);
        assertEquals(0, model.selectedIndex(), "selection resets to Resume");
        assertEquals(PauseMenuModel.Action.RESUME, model.selectedAction(), "selected action is RESUME");
        assertEquals("", model.statusText(), "status text cleared on open");
        assertEquals(PauseMenuModel.StatusTone.NONE, model.statusTone(), "status tone cleared on open");
        assertEquals(2, model.fastSpeed(), "fast-forward speed persists across menu reopen");
    }

    private static void testNavigationWrapsAcrossFiveItems() {
        PauseMenuModel model = new PauseMenuModel();
        model.open(false, 0L);

        assertEquals(5, PauseMenuModel.Action.values().length, "5 core menu items");
        assertEquals(PauseMenuModel.Action.RESUME, model.selectedAction(), "start at RESUME");

        model.move(-1);
        assertEquals(PauseMenuModel.Action.QUIT, model.selectedAction(), "up from RESUME wraps to QUIT");

        model.move(1);
        assertEquals(PauseMenuModel.Action.RESUME, model.selectedAction(), "down from QUIT wraps to RESUME");

        model.move(1);
        assertEquals(PauseMenuModel.Action.SAVE_STATE, model.selectedAction(), "index 1 is SAVE_STATE");
        model.move(1);
        assertEquals(PauseMenuModel.Action.LOAD_STATE, model.selectedAction(), "index 2 is LOAD_STATE");
        model.move(1);
        assertEquals(PauseMenuModel.Action.FAST_FORWARD, model.selectedAction(), "index 3 is FAST_FORWARD");
        model.move(1);
        assertEquals(PauseMenuModel.Action.QUIT, model.selectedAction(), "index 4 is QUIT");

        model.cycleFastSpeed(1);
        assertEquals(PauseMenuModel.StatusTone.INFO, model.statusTone(), "status set before move");
        model.move(1);
        assertEquals("", model.statusText(), "status text clears on navigation");
        assertEquals(PauseMenuModel.StatusTone.NONE, model.statusTone(), "status tone clears on navigation");
    }

    private static void testLoadStateDisabledWhenMissing() {
        PauseMenuModel model = new PauseMenuModel();
        long now = millis(2026, 12, 21, 16, 5);
        model.open(false, 0L);

        assertEquals(false, model.isLoadEnabled(), "Load state disabled when no .ss exists");
        assertEquals("No saved state", model.loadSubtitle(now, ZONE, LOCALE), "missing state subtitle");
    }

    private static void testLoadStateTimestampFormatting() {
        long now = millis(2026, 12, 21, 16, 5);

        assertEquals("Today 4:05 PM",
                PauseMenuModel.formatTimestamp(millis(2026, 12, 21, 16, 5), now, ZONE, LOCALE),
                "same day timestamp");
        assertEquals("Yesterday 9:15 AM",
                PauseMenuModel.formatTimestamp(millis(2026, 12, 20, 9, 15), now, ZONE, LOCALE),
                "yesterday timestamp");
        assertEquals("Dec 18, 11:30 PM",
                PauseMenuModel.formatTimestamp(millis(2026, 12, 18, 23, 30), now, ZONE, LOCALE),
                "earlier same year timestamp");
        assertEquals("Dec 20, 2025",
                PauseMenuModel.formatTimestamp(millis(2025, 12, 20, 14, 0), now, ZONE, LOCALE),
                "different year timestamp");

        PauseMenuModel model = new PauseMenuModel();
        model.open(true, millis(2026, 12, 21, 16, 5));
        assertEquals(true, model.isLoadEnabled(), "Load state enabled when .ss exists");
        assertEquals("Today 4:05 PM", model.loadSubtitle(now, ZONE, LOCALE), "subtitle shows formatted timestamp");
    }

    private static void testFastForwardCyclesInline() {
        PauseMenuModel model = new PauseMenuModel();
        assertEquals(4, model.fastSpeed(), "default speed is 4x");
        assertEquals("4x", model.fastSpeedLabel(), "default label");

        assertEquals(2, model.cycleFastSpeed(1), "4x -> 2x");
        assertEquals("2x", model.fastSpeedLabel(), "2x label");
        assertEquals("Fast-forward 2x (hold R2)", model.statusText(), "2x status text");
        assertEquals(PauseMenuModel.StatusTone.INFO, model.statusTone(), "2x status tone");

        assertEquals(3, model.cycleFastSpeed(1), "2x -> 3x");
        assertEquals(4, model.cycleFastSpeed(1), "3x -> 4x");

        assertEquals(3, model.cycleFastSpeed(-1), "4x -> 3x reverse");
        assertEquals(2, model.cycleFastSpeed(-1), "3x -> 2x reverse");
        assertEquals(4, model.cycleFastSpeed(-1), "2x -> 4x reverse");
    }

    private static void testFastForwardRestoresAndSanitizesSavedSpeed() {
        assertEquals(2, new PauseMenuModel(2).fastSpeed(), "restores saved 2x");
        assertEquals(3, new PauseMenuModel(3).fastSpeed(), "restores saved 3x");
        assertEquals(4, new PauseMenuModel(4).fastSpeed(), "restores saved 4x");
        assertEquals(4, new PauseMenuModel(1).fastSpeed(), "below min falls back to 4x");
        assertEquals(4, new PauseMenuModel(0).fastSpeed(), "zero falls back to 4x");
        assertEquals(4, new PauseMenuModel(5).fastSpeed(), "above max falls back to 4x");
        assertEquals(4, new PauseMenuModel(-3).fastSpeed(), "negative falls back to 4x");
    }

    private static void testSaveStateUpdatesLoadStateAndBanner() {
        PauseMenuModel model = new PauseMenuModel();
        long now = millis(2026, 12, 21, 16, 10);
        model.open(false, 0L);

        model.onSaveResult(false, false, 0L);
        assertEquals("Could not save state", model.statusText(), "save error banner");
        assertEquals(PauseMenuModel.StatusTone.ERROR, model.statusTone(), "save error tone");
        assertEquals(false, model.isLoadEnabled(), "load still disabled after failed save");

        model.onSaveResult(true, true, now);
        assertEquals("State saved", model.statusText(), "save success banner");
        assertEquals(PauseMenuModel.StatusTone.SUCCESS, model.statusTone(), "save success tone");
        assertEquals(true, model.isLoadEnabled(), "load enabled after successful save");
        assertEquals("Today 4:10 PM", model.loadSubtitle(now, ZONE, LOCALE), "load subtitle updated immediately");
    }

    private static void testLoadStateBannerOutcomes() {
        PauseMenuModel model = new PauseMenuModel();
        model.open(false, 0L);

        model.onLoadAttempt(false, false);
        assertEquals("No saved state", model.statusText(), "missing state banner");
        assertEquals(PauseMenuModel.StatusTone.INFO, model.statusTone(), "missing state tone");

        model.open(true, millis(2026, 12, 21, 16, 0));
        model.onLoadAttempt(true, false);
        assertEquals("Could not load state", model.statusText(), "load failure banner");
        assertEquals(PauseMenuModel.StatusTone.ERROR, model.statusTone(), "load failure tone");

        model.onLoadAttempt(true, true);
        assertEquals("State loaded", model.statusText(), "load success banner");
        assertEquals(PauseMenuModel.StatusTone.SUCCESS, model.statusTone(), "load success tone");
    }

    private static long millis(int year, int month, int day, int hour, int minute) {
        return ZonedDateTime.of(year, month, day, hour, minute, 0, 0, ZONE).toInstant().toEpochMilli();
    }

    private static void assertEquals(Object expected, Object actual, String message) {
        if (expected == null ? actual != null : !expected.equals(actual)) {
            throw new AssertionError(message + ": expected <" + expected + "> but was <" + actual + ">");
        }
        passed++;
    }
}
