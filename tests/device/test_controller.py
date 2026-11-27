"""Run all ESP-IDF Unity cases and collect their results."""


def test_controller(dut):
    dut.expect_exact("Press ENTER to see the list of tests.", timeout=30)
    dut.write("*")
    dut.expect_unity_test_output(timeout=30)
    assert dut.testsuite.testcases, "The test firmware registered no Unity cases"
