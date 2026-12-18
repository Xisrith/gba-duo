plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

android {
    namespace = "com.khumam.gbaduo"
    compileSdk = 35
    ndkVersion = "27.2.12479018"

    defaultConfig {
        applicationId = "com.khumam.gbaduo"
        minSdk = 30
        targetSdk = 35
        versionCode = 24
        versionName = "1.0.7"
        // True once RetroAchievements has approved GBADuo for hardcore; see HardcoreMode.unlocksAsHardcore.
        buildConfigField("boolean", "RA_HARDCORE_APPROVED", "false")

        ndk {
            abiFilters += "arm64-v8a"
        }
        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_shared")
            }
        }
    }

    buildTypes {
        debug {
            // Installs beside the official release (different signing key), so its saves and packs stay untouched.
            applicationIdSuffix = ".dev"
            versionNameSuffix = "-dev"
            // The core optimised as in a release (a Debug native build has none: full speed, but no room to
            // fast-forward); the app stays debuggable.
            externalNativeBuild {
                cmake {
                    arguments += listOf("-DCMAKE_BUILD_TYPE=Release")
                }
            }
        }
        release {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            signingConfig = signingConfigs.getByName("debug")
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    buildFeatures {
        buildConfig = true // RetroAchievements' User-Agent carries the version
    }

    kotlinOptions {
        jvmTarget = "17"
    }

    testOptions {
        unitTests.isReturnDefaultValues = true
        // Robolectric tests build real screens from the app's layouts and strings.
        unitTests.isIncludeAndroidResources = true
    }
}

dependencies {
    implementation("androidx.documentfile:documentfile:1.0.1")
    // .7z ROM archives (RomArchive); xz is its LZMA/LZMA2 codec.
    implementation("org.apache.commons:commons-compress:1.27.1")
    implementation("org.tukaani:xz:1.10")
    implementation("androidx.recyclerview:recyclerview:1.3.2")
    implementation("com.google.android.material:material:1.12.0")

    testImplementation("junit:junit:4.13.2")
    testImplementation("org.json:json:20231013")
    // Runs the screen tests (settings, quick menu, language) against real Android views.
    testImplementation("org.robolectric:robolectric:4.14.1")
    testImplementation("androidx.test:core:1.5.0")
}
