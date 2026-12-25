# Skyrim cooperativo: plan de diseño

Este fork parte de Skyrim Together Reborn y busca que dos amigos vivan **una misma partida**, no un servidor con
desconocidos. La referencia es el *Seamless Co-op* de Dark Souls: entrar es inmediato, caer no expulsa a nadie y cada
uno se lleva su recompensa.

## Principios

1. **Nada de consola ni direcciones.** Un código corto por persona; quien pueda abrir la partida, la abre.
2. **El mundo lo explica el juego.** El mod habla poco, una sola vez y cuando viene al caso.
3. **Lo compartido se elige.** El botín es de cada uno; ceder algo es un gesto deliberado: el baúl.
4. **Caer es un problema del grupo.** Hay tiempo para rescatar al amigo; morir cuesta, pero se puede remediar.
5. **La interfaz pesa poco.** Se dibuja en la CPU: nada de animaciones sin fin, desenfoques ni zonas grandes que cambien.

## Sistemas

### Llegada: la carreta de Helgen
- Cada uno escribe el código del otro. Se encuentran en el servidor que ambos alcancen y el viaje empieza solo.
- Los dos van en la misma carreta, uno frente al otro. Quien entra después se sienta en su pantalla en el sitio en que
  el otro lo ve, y vuelve al suyo para bajar.
- Llevan una bolsa en la cabeza hasta que eligen aspecto y nombre.
- Los subtítulos hablan en plural (español e inglés). Las voces son las originales, en singular.
- Durante la introducción solo se sincronizan los jugadores: la escena la dirige cada juego.

### Grupo
- El servidor forma el grupo al entrar el primer jugador y suma a los que llegan, vengan de la carreta, de un personaje
  nuevo o de una partida guardada. Sin grupo no hay rescate, ni amigos en la brújula, ni misiones compartidas.

### Historia
- Cada uno guarda su partida: nivel, habilidades, objetos y oro son suyos. La historia avanza para los dos mientras juegan juntos.
- Al reunirse, cada juego cuenta por dónde va. A quien esté por detrás se le ofrece ponerse al día (Y acepta, N rechaza,
  60 segundos): se ejecutan en orden las etapas que le faltan de la historia principal, las expansiones y los gremios.
- Quedan fuera la introducción de Helgen, los encargos aleatorios, la guerra civil y las misiones secundarias.
- Los logros de Steam y Epic funcionan aunque haya mods. Ponerse al día no da ninguno: son para quien juega esa parte.
- Que un rezagado empiece una misión no se la reinicia a quien ya la terminó.

### Botín propio (`Gameplay:bPersonalLoot`, activado)
- Cofres, cadáveres y objetos recogibles dan a cada jugador lo suyo.
- Lo que alguien tira al suelo lo ve cada uno por separado: para ceder objetos está el baúl.

### Baúl compartido
- Se abre con F2. Guarda hasta 300 montones, con mejoras y encantamientos, y muestra quién dejó cada cosa.
- Vive en el servidor (`campaign.dat`) y sobrevive entre sesiones. Los objetos se guardan por el nombre de su mod, así
  que cambiar el orden de carga no los corrompe.
- Al cerrarlo tras mover algo, y al recuperar el oro perdido, la partida se guarda sola. Sin eso, volver a una partida
  anterior duplicaba lo dejado y perdía lo recogido.
- Se escribe en un archivo aparte y se sustituye de golpe. Si está dañado se aparta como `.damaged`, no se borra.

### Caer y levantar (`Gameplay:uReviveSeconds`, 25)
- Con un amigo en pie en el grupo, quien cae resiste esos segundos.
- El amigo se acerca y mantiene E durante 3 segundos. Si el caído también la mantiene, se agarran de la mano y va el doble de rápido. El caído vuelve con el 40 % de la vida y 5 segundos de tregua.
- Si nadie queda en pie no hay espera inútil.

### Oro perdido (`Gameplay:fGoldLossFactor`, 0.1)
- Al morir se queda el 10 % del oro donde se cayó. El mod señala el camino cuando se está en la misma zona.
- Morir otra vez antes de recogerlo lo pierde para siempre.

### Enemigos (`Gameplay:uEnemyToughness`, 60; `Gameplay:uEnemyDamage`, 15)
- Por cada amigo **cercano y en pie**, los enemigos aguantan un 60 % más y pegan un 15 % más.
- Dos personas hacen el doble de daño: un 60 % más de aguante deja el combate algo más corto que en solitario, pero
  lejos de trivial. Si os separáis, cada uno pelea con enemigos normales.
- La dificultad por defecto es Adepto, la del juego.

### Hablar entre jugadores (E)
- E sobre el amigo abre una conversación como con cualquier personaje: intercambiar, piedra papel o tijera, dados y gestos.
- Lo que necesita a los dos se pide: al otro le sale la solicitud (Y acepta, N rechaza, 20 segundos).
- El intercambio abre a la vez el baúl compartido en las dos pantallas. Lo que nadie coge se queda en el baúl.
- Ninguna jugada se enseña hasta que han elegido los dos.

### Bailes (B)
- B abre una rueda con ocho bailes: ratón, flechas o números para elegir; también vale mantener B, apuntar y soltar. Se cierra con B, Esc o clic derecho.
- Las figuras de la rueda son constelaciones que bailan lo mismo que hará el personaje.
- El baile sigue hasta que el jugador camina, nada, se sienta, cae o entra en combate. Se ve en tercera persona y la cámara vuelve sola a como estaba.
- Todos los clientes siguen el reloj del servidor: quienes eligen el mismo baile lo hacen a compás.
- Las coreografías son propias y están en `Dances.cpp`; el mod mueve los huesos, con los pies fijados al suelo por cinemática inversa. `models/emotes.ts` sale de esas mismas poses: si cambia un baile, hay que volver a generarlo.

### Introducción del mod
Cuatro avisos de una frase, cada uno una sola vez: hablar con el compañero, botín propio y enemigos (al terminar Helgen), y
el oro perdido la primera vez que ocurre.

## Interfaz

Cada situación tiene su forma, tomada de lo que ya funciona en el juego y en los mods que rehacen sus menús:

| Situación | Forma | Referencia |
|---|---|---|
| Baúl e intercambio | Dos paneles, uno a cada lado, con categorías por icono y columnas; el mundo se ve en medio | SkyUI |
| Hablar | Lista de temas a la derecha, sin ventana; teclas 1 a 9 | El diálogo del juego, Better Dialogue Controls |
| Aviso importante (rescate) | Título centrado con filete, 4,5 segundos | «Misión completada» del juego |
| Aviso menor y consejo | Una línea bajo la brújula | Avisos del juego |
| Lugar al que volver (oro) | Marca en la brújula; la distancia, solo al mirarla | Compass Navigation Overhaul |
| Cuenta atrás y progreso | Un guerrero de estrellas que se apaga con el tiempo y se pone en pie con la ayuda | HUD del juego |
| Pregunta de un amigo | Dos teclas sobre el juego, sin quitar el control | QuickLoot |
| Grupo, chat y ajustes (F2) | Panel lateral | Inventario del juego |

La selección es una franja de luz entre dos filetes. Sin tarjetas, sin bordes de color a un lado y sin anillos de carga.

| Uso | Color |
|---|---|
| Fondo, pizarra | `#14171a` |
| Bordes, hierro | `#3b4147` |
| Texto, hueso | `#e4e7e7` |
| Texto secundario, ceniza | `#a4a9ab` |
| Logros, plata | `#d3dde2` |
| Amigos y encantamientos, escarcha | `#8fc3d6` |
| Peligro, sangre | `#a3352c` |

Futura condensada, como el juego. F2 abre un panel lateral a la manera del inventario; las ventanas aparecen a su lado.
El motivo propio son dos constelaciones, una por viajero: la del amigo está apagada hasta que llega.

## Compatibilidad

- Windows (Steam y Epic, 1.7.104) y Linux con Proton. La tabla de direcciones de Epic se genera con
  `Tools/Scripts/epic_addrlib.py`.
- Todos necesitan la misma compilación del mod.

## Al actualizar

`server/config/STServer.ini` guarda los valores de la versión anterior y manda sobre los nuevos. Si viene de antes de
este plan, hay que apartarlo para que el servidor escriba uno nuevo; si no, el oro perdido y la dificultad no cambian.

## Pendiente

- Reanimar y hablar con mando.
- Más de un amigo en la carreta.
- Compartir los objetos que se tiran al suelo.
- Conservar el nombre propio de un objeto que pasa por el baúl.

## Dibujos y animaciones

- Las constelaciones del menú de habilidades son el dibujo propio del mod: piedra, papel, tijera y los dados. Se trazan estrella a estrella; la figura vencida se apaga y sus estrellas caen.
- Teclas, filetes y rombos copian los del propio juego. Las animaciones solo responden a algo que ha pasado: abrir un panel, recibir un objeto, levantarse.
- Los personajes también actúan, y lo ve el compañero: tienden la mano al intercambiar, se rinden o se ríen al acabar la ronda, y se agachan a levantar al caído. Cuando este acepta la ayuda, los dos extienden el brazo hacia el otro. En la pantalla del compañero el caído también se arrodilla: el juego lo dejaría tendido como un cadáver, incluso después de levantarse.
- Piedra, papel o tijera se juega con la mano: tres sacudidas del puño y la figura. El juego no trae esa animación, así que el mod mueve los huesos del brazo derecho (`HandMoves`), con poses calculadas a partir de su esqueleto.
