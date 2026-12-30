# Libreria con i parser delle risposte JSON e i modelli dei dati (senza dipendenze
# dalle schede dell'applicazione), condivisa tra l'eseguibile e i test.
qt_add_library(qviaggiatreno_core STATIC
    parser_italo.cpp parser_italo.h
    parser_arenaways.cpp parser_arenaways.h
    modello_viaggiatreno.cpp modello_viaggiatreno.h
    modello_stazione.cpp modello_stazione.h
    parser_stazione_italo.cpp parser_stazione_italo.h
    parser_json_viaggiatreno.cpp parser_json_viaggiatreno.h
    mappa_core.cpp mappa_core.h
)
target_include_directories(qviaggiatreno_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(qviaggiatreno_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

qt_add_executable(qviaggiatreno WIN32 MACOSX_BUNDLE
    main.cpp
    config.cpp config.h
    debug_rete.cpp debug_rete.h
    dialogo_configurazione.cpp dialogo_configurazione.h dlgconfigurazione.ui
    dialogo_nomestazione.cpp dialogo_nomestazione.h dlgnomestazione.ui
    download_viaggiatreno.cpp download_viaggiatreno.h
    items.cpp items.h
    mappa_stazioni.cpp mappa_stazioni.h
    mappa_tile.cpp mappa_tile.h
    mappa_treno.cpp mappa_treno.h
    qledindicator.cpp qledindicator.h
    qviaggiatreno.cpp qviaggiatreno.h
    qviaggiatrenoslots.cpp
    qviaggiatrenoslots_schede.cpp
    schedalistatreni.cpp schedalistatreni.h schedalistatreni_widget.cpp
    schedastazione.cpp schedastazione.h schedastazione_widget.cpp wgtstazione.ui
    schedatreno.cpp schedatreno.h schedatreno_widget.cpp
    schedaviaggiatreno.cpp schedaviaggiatreno.h
    application.qrc
)
target_compile_definitions(qviaggiatreno PRIVATE QVT_VERSION="${PROJECT_VERSION}")
target_link_libraries(qviaggiatreno PRIVATE
    qviaggiatreno_core
    Qt6::Network
    Qt6::Xml
)

install(TARGETS qviaggiatreno
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
