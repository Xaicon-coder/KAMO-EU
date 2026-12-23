@ECHO OFF
SET DIR=%~dp0
SET CLASSPATH=%DIR%gradle\wrapper\gradle-wrapper.jar
SET JAVA=java.exe
IF DEFINED JAVA_HOME SET JAVA=%JAVA_HOME%\bin\java.exe
"%JAVA%" -classpath "%CLASSPATH%" org.gradle.wrapper.GradleWrapperMain %*
