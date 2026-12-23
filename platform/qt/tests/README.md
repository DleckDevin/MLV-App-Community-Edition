# Scripting checks

This standalone QtTest target exercises the scripting API without adding a test binary to the main application project:

```sh
qmake platform/qt/tests/ScriptingTest.pro
make
./scripting-test
```

The test uses temporary script, context, and output directories. It does not modify the application's installed script directory.

The external-process helper can be checked independently with:

```sh
qmake platform/qt/tests/ExternalToolTest.pro
make
./external-tool-test
```
