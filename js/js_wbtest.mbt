// Unit tests for `laplaceliu/tycho_webgpu/js` (safe on headless Node without navigator.gpu).

///|
test "available() and Device::request() degrade cleanly without navigator.gpu" {
  let ok = available()
  if !ok {
    let dev = Device::request("tycho-webgpu-js-test")
    assert_eq(dev.state(), DeviceState::Failed)
    assert_false(dev.is_ready())
    assert_true(dev.take_error().length() > 0)
    dev.destroy()
  }
}
