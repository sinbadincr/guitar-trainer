package com.guitartrainer

import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithTag
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.rule.GrantPermissionRule
import org.junit.Rule
import org.junit.Test
import org.junit.rules.RuleChain
import org.junit.runner.RunWith

/**
 * Launches the real activity with the microphone permission granted and checks that the tuner
 * screen is up: the resting block and the label strip exist. Room noise may produce a reading,
 * so the test does not assert which of the two blocks is visible.
 */
@RunWith(AndroidJUnit4::class)
class TunerSmokeTest {
    private val permission = GrantPermissionRule.grant(android.Manifest.permission.RECORD_AUDIO)
    private val compose = createAndroidComposeRule<MainActivity>()

    @get:Rule
    val rules: RuleChain = RuleChain.outerRule(permission).around(compose)

    @Test
    fun tunerScreenShowsRestingBlockAndStrip() {
        compose.onNodeWithTag("tuner_resting", useUnmergedTree = true).assertExists()
        compose.onNodeWithTag("tuner_strip", useUnmergedTree = true).assertExists()
    }
}
