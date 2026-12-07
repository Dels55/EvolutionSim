plugins { id("com.android.application"); id("org.jetbrains.kotlin.android") }
android {
    namespace = "com.evolution.sim"
    compileSdk = 34
    ndkVersion = "25.2.9519653"
    defaultConfig {
        applicationId = "com.evolution.sim"
        minSdk = 26; targetSdk = 34; versionCode = 1; versionName = "1.0"
        externalNativeBuild { cmake { cppFlags("-std=c++20 -O3") } }
    }
    externalNativeBuild { cmake { path = file("src/main/cpp/CMakeLists.txt") } }
    buildFeatures { compose = true }
    composeOptions { kotlinCompilerExtensionVersion = "1.5.8" }
}
dependencies {
    implementation(platform("androidx.compose:compose-bom:2024.02.00"))
    implementation("androidx.compose.ui:ui"); implementation("androidx.compose.material3:material3")
    implementation("androidx.activity:activity-compose:1.8.2")
}
