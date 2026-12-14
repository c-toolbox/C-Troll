def url = "https://github.com/c-toolbox/C-Troll";
def branch = env.BRANCH_NAME

parallel tools: {
  node("tools") {
    stage("tools/scm") {
      deleteDir();
      checkout scm;
    }
    stage("tools/cppcheck/run") {
      sh(
        script: "cppcheck --platform=win64 --enable=all --quiet --xml --xml-version=2 -I src/common/include --suppress=unusedFunction --suppress=missingInclude -UJSON_ASSERT -UJSON_CATCH_USER -DJSON_DISABLE_ENUM_SERIALIZATION=0 -UJSON_HAS_EXPERIMENTAL_FILESYSTEM -UJSON_HAS_FILESYSTEM -UJSON_HAS_RANGES -UJSON_HAS_THREE_WAY_COMPARISON -UJSON_HEDLEY_ALWAYS_INLINE -UJSON_HEDLEY_VERSION -UJSON_HEDLEY_ARM_VERSION -UJSON_HEDLEY_ARM_VERSION_CHECK -UJSON_HAS_CPP_11 -UJSON_HAS_CPP_14 -UJSON_HAS_CPP_17 -UJSON_HAS_CPP_20 src 2> cppcheck.xml",
        label: "Run CPPCheck"
      )
    }
    stage("tools/cppcheck/record") {
      recordIssues(
        id: "tools-cppcheck",
        tool: cppCheck(pattern: "cppcheck.xml")
      )
    }
    cleanWs()
  } // node('tools')
},
windows_msvc: { // windows/build(msvc)
  node("windows") {
    stage("windows-msvc/scm") {
      deleteDir();
      checkout scm
    }
    stage("windows-msvc/build") {
      cmakeBuild([
        buildDir: "build",
        installation: "InSearchPath",
        cmakeArgs: "--preset windows-msvc",
        steps: [[ args: "--config Debug -- /nologo /m:6", withCmake: true ]]
      ])
      recordIssues(
        id: "windows-msvc",
        tool: msBuild()
      )
    }
    stage("windows-msvc/test") {
      // The results are recorded even if tests fail, so that the failing tests show up in
      // Jenkins. The relative path of the JUnit file is resolved against the build
      // directory
      try {
        bat(
          script: "ctest --preset debug --output-junit ctest-results.xml",
          label: "Run unit tests"
        )
      }
      finally {
        junit(testResults: "build/ctest-results.xml", allowEmptyResults: true)
      }
    }
    cleanWs()
  } // node('windows')
}
