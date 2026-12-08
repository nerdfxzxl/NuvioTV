plugins { id("com.android.application") version "8.13.2" }

android {
    namespace = "com.nuvio.tv.nativefixture"
    compileSdk = 35
    defaultConfig {
        applicationId = "com.nuvio.tv.nativefixture"
        minSdk = 24
        targetSdk = 35
        versionCode = 1
        versionName = "0.1-offline"
        ndk { abiFilters += providers.gradleProperty("fixtureAbi").get() }
    }
    sourceSets.getByName("main") {
        java.srcDir(providers.gradleProperty("sdlJava").get())
        assets.srcDir(providers.gradleProperty("fixtureAssets").get())
        jniLibs.srcDir(providers.gradleProperty("fixtureLibs").get())
    }
    packaging { jniLibs { useLegacyPackaging = true } }
}
