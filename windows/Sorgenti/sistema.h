// sistema.h - quello che dipende dal sistema e serve alla regia - SkIzZoLFs / LfsCrew - GPL v3
#pragma once
#include <string>
// AudioGridderServer gira su questo PC? 'alto' = gira da amministratore e il Bridge no: Windows gli nega immagini, clic e tasti
bool serverLocaleAcceso(std::string &versione, bool &alto);
std::string scegliCartella();                       // finestra di sistema; "" = annullato
