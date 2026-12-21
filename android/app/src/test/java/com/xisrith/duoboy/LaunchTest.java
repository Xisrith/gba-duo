package com.xisrith.duoboy;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;

/**
 * Standalone unit tests for {@link Launch}'s state-file naming and initial-state resolution.
 * Run with {@code javac -cp "$ANDROID_HOME/platforms/android-35/android.jar" ... && java ... com.xisrith.duoboy.LaunchTest}.
 */
public final class LaunchTest {
    private static int passed;

    private static void check(String name, Object expected, Object actual) {
        if (expected == null ? actual != null : !expected.equals(actual)) {
            throw new AssertionError(name + ": expected <" + expected + "> but got <" + actual + ">");
        }
        passed++;
    }

    public static void main(String[] args) throws IOException {
        File tmp = Files.createTempDirectory("duoboy-launch-test").toFile();
        try {
            File states = new File(tmp, "states");
            states.mkdirs();
            File rom = new File(tmp, "Pokemon - FireRed Version (USA, Europe) (Rev 1).gba");
            File noExtRom = new File(tmp, "homebrew");

            // Manual and auto state files live in separate slots
            File manual = Launch.stateFile(states, rom);
            File auto = Launch.autoStateFile(states, rom);
            check("manual state name", new File(states, "Pokemon - FireRed Version (USA, Europe) (Rev 1).ss"), manual);
            check("auto state name", new File(states, "Pokemon - FireRed Version (USA, Europe) (Rev 1).auto.ss"), auto);
            check("no-ext manual", new File(states, "homebrew.ss"), Launch.stateFile(states, noExtRom));
            check("no-ext auto", new File(states, "homebrew.auto.ss"), Launch.autoStateFile(states, noExtRom));

            // Manual .ss exists, but .auto.ss does NOT exist
            Files.write(manual.toPath(), new byte[] {1});
            check("resume=true without auto.ss falls back to cold boot",
                    null, Launch.resolveInitialState(null, true, states, rom));
            check("explicit opt-in: resume=false without state returns null",
                    null, Launch.resolveInitialState(null, false, states, rom));

            // Now .auto.ss exists
            Files.write(auto.toPath(), new byte[] {2});
            check("explicit opt-in: resume=false ignores existing auto.ss",
                    null, Launch.resolveInitialState(null, false, states, rom));
            check("resume=true loads existing auto.ss",
                    auto.getPath(), Launch.resolveInitialState(null, true, states, rom));

            // Explicit --es state (relative and absolute)
            check("relative state resolves under states dir",
                    new File(states, "firered-party6_grass.ss").getPath(),
                    Launch.resolveInitialState("firered-party6_grass.ss", false, states, rom));
            check("absolute state is preserved as-is",
                    "/storage/emulated/0/states/custom.ss",
                    Launch.resolveInitialState("/storage/emulated/0/states/custom.ss", false, states, rom));
            check("explicit state takes precedence over resume=true",
                    new File(states, "override.ss").getPath(),
                    Launch.resolveInitialState("override.ss", true, states, rom));

            // Blank state string is ignored
            check("blank state with resume=true uses auto.ss",
                    auto.getPath(), Launch.resolveInitialState("   ", true, states, rom));
            check("blank state with resume=false returns null",
                    null, Launch.resolveInitialState("   ", false, states, rom));

            System.out.println("LaunchTest: " + passed + " checks passed.");
        } finally {
            deleteRecursive(tmp);
        }
    }

    private static void deleteRecursive(File file) {
        File[] children = file.listFiles();
        if (children != null) {
            for (File child : children) {
                deleteRecursive(child);
            }
        }
        file.delete();
    }
}
