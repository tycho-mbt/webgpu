// Unit tests for `laplaceliu/tycho_webgpu/native` that must hold without a GPU.

///|
test "available() is a safe probe and reports why it failed" {
  let ok = available()
  let message = last_error()
  assert_true(ok || message.length() > 0)
}
