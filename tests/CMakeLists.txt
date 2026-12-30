# Un eseguibile per ogni sorgente di test, collegato alla libreria con i parser
foreach(test_name tst_parserjsonviaggiatreno tst_italo tst_arenaways tst_mappa)
    qt_add_executable(${test_name} ${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE qviaggiatreno_core Qt6::Test)
    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
