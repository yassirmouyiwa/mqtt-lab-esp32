#include <unity.h>
#include "alarm.h"

void setUp() {}
void tearDown() {}

static const unsigned long D = Alarm::ARMING_DELAY_MS;

static Alarm armed() {
  Alarm a;
  a.arm(0);
  a.update(D, -1, false);
  return a;
}

static void expectState(AlarmState s, const Alarm& a) {
  TEST_ASSERT_EQUAL_STRING(alarmStateName(s), alarmStateName(a.state()));
}

void test_disarmed_ignores_sensors() {
  Alarm a;
  for (int i = 0; i < 10; i++) a.update(i * 100, 10, true);
  expectState(AlarmState::Disarmed, a);
}

void test_arming_delay() {
  Alarm a;
  a.arm(1000);
  for (unsigned long t = 1000; t < 1000 + D; t += 100) a.update(t, 10, true);
  expectState(AlarmState::Arming, a);
  TEST_ASSERT_EQUAL(1, a.armingSecondsLeft(1000 + D - 1));
  a.update(1000 + D, -1, false);
  expectState(AlarmState::Armed, a);
}

void test_distance_needs_consecutive_hits() {
  Alarm a = armed();
  a.update(D + 100, 20, false);
  a.update(D + 200, 20, false);
  a.update(D + 300, -1, false);   // interruption : le compteur repart de zero
  a.update(D + 400, 20, false);
  a.update(D + 500, 20, false);
  expectState(AlarmState::Armed, a);
  a.update(D + 600, 18, false);
  expectState(AlarmState::Triggered, a);
  TEST_ASSERT_EQUAL_STRING("distance", alarmSourceName(a.source()));
  TEST_ASSERT_EQUAL(18, a.triggerDistance());
}

void test_no_echo_and_threshold_do_not_trigger() {
  Alarm a = armed();
  for (int i = 0; i < 10; i++) a.update(D + i, i % 2 ? -1 : a.threshold(), false);
  for (int i = 0; i < 10; i++) a.update(D + i, a.threshold(), false);
  expectState(AlarmState::Armed, a);
}

void test_ir_triggers() {
  Alarm a = armed();
  for (int i = 0; i < Alarm::CONFIRM_COUNT; i++) a.update(D + i, -1, true);
  expectState(AlarmState::Triggered, a);
  TEST_ASSERT_EQUAL_STRING("ir", alarmSourceName(a.source()));
}

void test_triggered_latches_until_disarm() {
  Alarm a = armed();
  for (int i = 0; i < 3; i++) a.update(D + i, 10, false);
  a.update(D + 10, 180, false);
  a.arm(D + 20);                  // "arm" ne doit pas acquitter
  expectState(AlarmState::Triggered, a);
  a.disarm();
  expectState(AlarmState::Disarmed, a);
}

void test_threshold_limits() {
  Alarm a;
  TEST_ASSERT_FALSE(a.setThreshold(Alarm::THRESHOLD_MIN - 1));
  TEST_ASSERT_FALSE(a.setThreshold(Alarm::THRESHOLD_MAX + 1));
  TEST_ASSERT_TRUE(a.setThreshold(80));
  TEST_ASSERT_EQUAL(80, a.threshold());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_disarmed_ignores_sensors);
  RUN_TEST(test_arming_delay);
  RUN_TEST(test_distance_needs_consecutive_hits);
  RUN_TEST(test_no_echo_and_threshold_do_not_trigger);
  RUN_TEST(test_ir_triggers);
  RUN_TEST(test_triggered_latches_until_disarm);
  RUN_TEST(test_threshold_limits);
  return UNITY_END();
}
