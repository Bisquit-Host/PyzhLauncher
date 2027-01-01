cmake_minimum_required(VERSION 3.15)
project(launcher Java)
find_package(Java 9 REQUIRED COMPONENTS Development)

include(UseJava)
set(CMAKE_JAVA_JAR_ENTRY_POINT JavaCheck)
# These jars are loaded by the game's JVM, so they have to run on Java 8. This is also the oldest release JDK 25 can target.
set(CMAKE_JAVA_COMPILE_FLAGS --release 8 -Xlint:-options -Xlint:deprecation -Xlint:unchecked)

set(SRC
    JavaCheck.java
)

add_jar(JavaCheck ${SRC})
install_jar(JavaCheck "${JARS_DEST_DIR}")
