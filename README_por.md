<!-- =============================================================================
NEXUSWAVE-NODE-IP-MPX
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/NEXUSWAVE_BANNER.svg" alt="NEXUSWAVE-NODE-IP-MPX banner" width="100%">
</p>

# NEXUSWAVE-NODE-IP-MPX

<p align="center">
  <a href="README.md">English</a> |
  <a href="README_spa.md">Español</a> |
  <a href="README_deu.md">Deutsch</a> |
  <a href="README_fra.md">Français</a> |
  <a href="README_ita.md">Italiano</a> |
  <a href="README_jpn.md">日本語</a> |
  <a href="README_zho.md">简体中文</a> |
  <b>Português</b>
</p>

### Áudio IP para MPX estéreo e RDS

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL--3.0--or--later-0284c7.svg" alt="License">
  <img src="https://img.shields.io/badge/Version-0.0.6-1d4ed8.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-94a3b8.svg" alt="Maturity">
</p>

---

**Ponto da situação:** versão 0.0.6. Por agora, existem as primeiras peças da cadeia de áudio, experimentadas apenas com testes automáticos e em simulação; as restantes funções descritas abaixo estão previstas. Nada foi experimentado em hardware real.

| | |
|---|---|
| Testes | 41 (`ctest`, `unittest`) |

## Resumo

O NEXUSWAVE é uma plataforma modular de nós, subsistemas e ferramentas para gerar, processar, distribuir, supervisionar e controlar a radiodifusão FM analógica. Trabalha com MPX em banda base; não gera nem amplifica RF.

O primeiro nó do ecossistema: recebe áudio por IP, processa-o e entrega MPX estéreo com RDS numa saída analógica. Não gera nem amplifica RF. O hardware não está decidido e o firmware nunca correu numa placa. Hoje tem, experimentado apenas em simulação num PC: o descodificador de pacotes de áudio RTP (L16 e L24), a entrada de áudio de rede com um buffer que acompanha o desvio do relógio, uma cópia bloqueada da biblioteca AUDIO-DSP e o publicador do estado da cadeia de áudio por MQTT, com o estado real do limitador de picos e o nível medido. O nó e a cadeia num computador aceitam as definições RDS enviadas pelo NEXUSWAVE-STUDIO (a ordem rds.apply) e aplicam-nas no modulador; experimentado com testes no PC e dobles, não numa placa. A cadeia completa pode também correr num computador, simulada de origem e sem emissor. Pode juntar dois caminhos de rede que transportam o mesmo fluxo, repor a ordem dos pacotes atrasados e reconstruir os perdidos a partir da paridade (desligado por predefinição), e recusa definições de rede inseguras; experimentado apenas numa simulação com semente fixa. Para a placa Waveshare ESP32-P4-ETH o seu firmware tem ainda a rede, as definições pela porta série e as atualizações assinadas (de um pacote ou do GitHub, ambas desligadas por predefinição); não foi executado na placa. Em direção ao AES67, a entrada lê também descrições SDP e multicast, segue o PTPv2 por software e acrescenta um desfasamento de ligação, relatórios RTCP e descrições anunciadas (SAP), cada um com o seu interruptor, vazio de origem. Marcas temporais por software, sem a precisão do PTP por hardware; experimentado com testes no PC e em loopback, não numa placa nem com equipamento AES67. O painel web do nó agrupa as definições por áreas (nó e rede, painel e atualizações e, quando o nó as tem, áudio na rede e potência do transmissor), com nomes em oito línguas e uma lista para tudo o que se liga ou desliga; experimentado num PC, não numa placa. As suas definições RDS aceitam também mensagens de trânsito (TMC) e avisos de emergência (EWS), ambos desligados de fábrica; o painel web liga-os e só inicia ou termina um aviso após uma confirmação, e um reinício nunca repõe um aviso. Experimentado apenas num PC, sem recetor.

## Capturas de ecrã

<p align="center">
  <img src="docs/screenshots/ip-mpx-panel.png" alt="A página estática do painel aberta num navegador. É uma primeira versão estática: não recebe dados e o firmware ainda não a serve." width="50%">
</p>

<p align="center"><em>A página estática do painel aberta num navegador. É uma primeira versão estática: não recebe dados e o firmware ainda não a serve.</em></p>

## Estado do projeto

🟢 Feito e verificado · 🟡 Funciona, com limites conhecidos · 🟠 Feito em parte ou por verificar · 🔴 Por fazer

| Área | Estado | O que significa aqui |
|---|---|---|
| Software | 🟠 | Escrito em parte: o estado da cadeia de áudio está feito e experimentado em simulação; as restantes funções previstas não estão escritas. |
| Testes | 🟠 | Testes automáticos com dados sintéticos e dobles; sem equipamento real, sem broker real e sem navegador. |
| Hardware | 🔴 | Nada correu em hardware real. |
| Documentação | 🟠 | Oito README e primeiras notas; crescerá com o código. |

## Âmbito previsto

- Receção de áudio IP com supervisão de fontes
- MPX estéreo e RDS com os motores do AUDIO-DSP
- Painel web, HTTP, WebSocket e MQTT para o servidor

## Arquitetura

<p align="center">
  <img src="images/architecture.svg" alt="NEXUSWAVE-NODE-IP-MPX - Arquitetura" width="100%">
</p>

Partes principais: Source supervision, Processing, MPX and RDS.

## Estrutura do repositório

<p align="center">
  <img src="images/repository-structure.svg" alt="NEXUSWAVE-NODE-IP-MPX - Estrutura do repositório" width="100%">
</p>

## Primeiros passos

Clone o repositório e execute a verificação e os testes (Python 3.11 ou superior; as restantes ferramentas dependem da linguagem do repositório):

```bash
git clone https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git
cd NEXUSWAVE-NODE-IP-MPX
python tools/nexuswave_ci_validate.py
python tools/nexuswave_project_tool.py build-test .
```

## Regras básicas

- Nada aqui está validado em hardware real; os resultados vêm de documentos, testes ou simuladores.
- As proteções críticas são físicas ou de um controlador independente; nenhuma função ou comando as anula e cada nó mantém autonomia local.
- Na bancada, use carga fictícia ou nenhum andar de RF e cumpra a lei do seu país.

## Repositórios relacionados

**NEXUSWAVE** é composto por repositórios independentes. Cada um tem a sua versão, os seus testes e o seu README; esta é a família completa:

* **[NEXUSWAVE-DOCS](https://github.com/JuanenRac/NEXUSWAVE-DOCS)** - Documentação, marca e gerador de README do NEXUSWAVE
* **[NEXUSWAVE-CORE](https://github.com/JuanenRac/NEXUSWAVE-CORE)** - Contratos, modelos e esquemas partilhados do NEXUSWAVE
* **[NEXUSWAVE-API](https://github.com/JuanenRac/NEXUSWAVE-API)** - Contrato HTTP, WebSocket e MQTT com versão do NEXUSWAVE
* **[NEXUSWAVE-SDK](https://github.com/JuanenRac/NEXUSWAVE-SDK)** - Bibliotecas cliente da API do NEXUSWAVE
* **[NEXUSWAVE-TEST](https://github.com/JuanenRac/NEXUSWAVE-TEST)** - Simuladores, vetores de conformidade e bancadas do NEXUSWAVE
* **[NEXUSWAVE-AUDIO-DSP](https://github.com/JuanenRac/NEXUSWAVE-AUDIO-DSP)** - Algoritmos DSP reutilizáveis e motores MPX e RDS
* **[NEXUSWAVE-FIRMWARE](https://github.com/JuanenRac/NEXUSWAVE-FIRMWARE)** - Software embebido comum dos nós NEXUSWAVE
* **NEXUSWAVE-NODE-IP-MPX** (este repositório) - Áudio IP para MPX estéreo e RDS
* **[NEXUSWAVE-NODE-RDS](https://github.com/JuanenRac/NEXUSWAVE-NODE-RDS)** - Nó de geração RDS
* **[NEXUSWAVE-NODE-AUDIO-PROCESSOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-AUDIO-PROCESSOR)** - Nó de processamento de áudio e redundância de fontes
* **[NEXUSWAVE-NODE-MONITOR](https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR)** - Monitor e analisador de áudio, MPX e RDS
* **[NEXUSWAVE-NODE-TRANSMITTER-CONTROL](https://github.com/JuanenRac/NEXUSWAVE-NODE-TRANSMITTER-CONTROL)** - Telemetria, alarmes e controlo autorizado de transmissores
* **[NEXUSWAVE-SERVER](https://github.com/JuanenRac/NEXUSWAVE-SERVER)** - Servidor de API do NEXUSWAVE
* **[NEXUSWAVE-NETWORK](https://github.com/JuanenRac/NEXUSWAVE-NETWORK)** - Transporte, descoberta e comunicação segura
* **[NEXUSWAVE-MONITORING](https://github.com/JuanenRac/NEXUSWAVE-MONITORING)** - Serviço de telemetria e alarmes do servidor
* **[NEXUSWAVE-UI](https://github.com/JuanenRac/NEXUSWAVE-UI)** - Componentes web partilhados e regras de design
* **[NEXUSWAVE-STUDIO](https://github.com/JuanenRac/NEXUSWAVE-STUDIO)** - Consola web do NEXUSWAVE
* **[NEXUSWAVE-HMI-LOCAL](https://github.com/JuanenRac/NEXUSWAVE-HMI-LOCAL)** - Ecrã tátil local de operação
* **[NEXUSWAVE-HARDWARE](https://github.com/JuanenRac/NEXUSWAVE-HARDWARE)** - Eletrónica, mecânica e cadeia MPX analógica
* **[NEXUSWAVE-TOOLS](https://github.com/JuanenRac/NEXUSWAVE-TOOLS)** - Utilitários de teste, diagnóstico e manutenção
* **[NEXUSWAVE-UPDATER](https://github.com/JuanenRac/NEXUSWAVE-UPDATER)** - Instala e atualiza o NEXUSWAVE num computador
* **[NEXUSWAVE-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-ANDROID)** - Operação remota e supervisão em Android
* **[NEXUSWAVE-IOS](https://github.com/JuanenRac/NEXUSWAVE-IOS)** - Operação e supervisão remotas no iPhone
* **[NEXUSWAVE-WATCH-ANDROID](https://github.com/JuanenRac/NEXUSWAVE-WATCH-ANDROID)** - Estado e alarmes num relógio Wear OS

## 👤 Autor

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## Licença

GPL-3.0-or-later. Ver [LICENSE](LICENSE). Verifique as licenças do código de terceiros antes de o reutilizar.
