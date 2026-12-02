plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

android {
    namespace = "com.guitartrainer"
    compileSdk {
        val (major, minor) = libs.versions.compileSdk.get().split(".").map { it.toInt() }
        version = release(major) { minorApiLevel = minor }
    }
    buildToolsVersion = libs.versions.buildTools.get()
    ndkVersion = libs.versions.ndk.get()

    defaultConfig {
        applicationId = "com.guitartrainer"
        minSdk = libs.versions.minSdk.get().toInt()
        targetSdk = libs.versions.targetSdk.get().toInt()
        versionCode = 1
        versionName = "0.1.0"

        ndk {
            abiFilters += listOf("arm64-v8a", "armeabi-v7a")
        }

        externalNativeBuild {
            cmake {
                // The Oboe prefab package is built against the shared C++ runtime.
                arguments += "-DANDROID_STL=c++_shared"
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = libs.versions.cmake.get()
        }
    }

    buildFeatures {
        compose = true
        prefab = true
    }

    buildTypes {
        debug {
            applicationIdSuffix = ".debug"
            externalNativeBuild {
                cmake {
                    arguments += "-DGT_ENABLE_RECORDING=ON"
                }
            }
        }
        release {
            // Debug signing is for development only; real signing comes before any distribution.
            signingConfig = signingConfigs.getByName("debug")
            isMinifyEnabled = false
            externalNativeBuild {
                cmake {
                    arguments += "-DGT_ENABLE_RECORDING=OFF"
                }
            }
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.foundation)
    implementation(libs.androidx.compose.material3)
    implementation(libs.androidx.activity.compose)
    implementation(libs.androidx.lifecycle.runtime.compose)
    implementation(libs.androidx.lifecycle.viewmodel.compose)
    implementation(libs.oboe)

    debugImplementation(libs.androidx.compose.ui.tooling)
}
