plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.jetbrains.kotlin.android)
}
android {
    namespace = "com.johndsdev.androidllm.superintelligence"
    compileSdk = 36
    ndkVersion = "29.0.14206865"
    defaultConfig {
        applicationId = "com.johndsdev.androidllm.superintelligence"
        minSdk = 33
        targetSdk = 35
        versionCode = 2
        versionName = "0.1.1-experimental"
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        ndk { abiFilters += (project.findProperty("nativeAbi")?.toString() ?: "arm64-v8a").split(",") }
    }
    signingConfigs {
        create("development") {
            storeFile = rootProject.file("signing/androidllm-dev.keystore")
            storePassword = "androidllm-dev"
            keyAlias = "androidllm"
            keyPassword = "androidllm-dev"
        }
    }
    buildTypes { debug { signingConfig = signingConfigs.getByName("development") } }
    externalNativeBuild { cmake { path = file("src/main/cpp/CMakeLists.txt"); version = "3.31.6" } }
    compileOptions { sourceCompatibility = JavaVersion.VERSION_17; targetCompatibility = JavaVersion.VERSION_17 }
    kotlin { jvmToolchain(17) }
}
dependencies {
    implementation("androidx.activity:activity-ktx:1.12.2")
    implementation("androidx.core:core-ktx:1.17.0")
    implementation("org.jsoup:jsoup:1.21.2")
    testImplementation(libs.junit)
    androidTestImplementation(libs.androidx.junit)
    androidTestImplementation("androidx.test:runner:1.7.0")
    androidTestImplementation("androidx.test:core:1.7.0")
}
