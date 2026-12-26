"""Tabela das cidades de viagem: só o que distingue cada lugar. O resto (água, parques, morros, avenidas) sai de gerar.py.

Cada cidade: id, nome, estado, país, centro (lat, lon), grupo (idioma, lojas e nomes de rua: ver GRUPOS), estilo (cores e prédios: ver ESTILOS),
clima, fuso, aeroportos [(nome, código, município, região, lat, lon)] (o primeiro é onde se chega), bairros "nome|lat|lon|tipo[andares]",
marcos (nome, tipo, lat, lon, forma: ver FORMAS) e avenidas (a primeira liga ao aeroporto).
As posições dos bairros e dos aeroportos são conferidas na Overture Maps por gerar.py; o que não for achado fica "não confirmado".
"""

ESTILOS = {  # cores das casas, cor de florada, quanto floresce, árvores por rua
    "tropical": (["#f2d9a0", "#9fd3c7", "#f4b6a6", "#fff4dc", "#c8e0f0", "#e9c46a", "#e7e2d4"], "#e8b23a", 0.25, 1.2),
    "colonial": (["#f6c453", "#e8806a", "#7fb8d6", "#f7efe0", "#a8d08d", "#d98cb3", "#e9dcc3"], "#d9468f", 0.25, 1.0),
    "metropole": (["#d9d6cf", "#c9c4ba", "#b8bcc0", "#e6dfd2", "#cdb79a", "#a9b0b6"], "#8f6bb3", 0.15, 0.9),
    "planalto": (["#f3f1ea", "#e8e4d8", "#dcdfe0", "#f0e6d2", "#cfd8d4"], "#e8c530", 0.35, 1.4),
    "araucaria": (["#efe3c8", "#d8c3a0", "#b5563f", "#e4e6e2", "#c9d3cc", "#d7a86e"], "#e8c530", 0.20, 1.5),
    "mediterraneo": (["#f7ead0", "#f2c9a1", "#e9b27a", "#fbf6ea", "#e8a48c", "#d9c7a3"], "#8f6bb3", 0.20, 1.0),
    "pastel": (["#fbf6ea", "#f6d98a", "#f2b8a0", "#a9cfe0", "#e8e2d0", "#c9dcc0"], "#8f6bb3", 0.30, 0.9),
    "haussmann": (["#e9e0cc", "#e2d6bd", "#efe8d8", "#d9cdb4", "#e6dcc6"], "#e9b8c8", 0.15, 1.5),
    "tijolo": (["#a5573f", "#8f4a38", "#b8694c", "#c9b79a", "#7d4334", "#d9cdb4"], "#e9b8c8", 0.20, 1.2),
    "rioplatense": (["#e6ddca", "#d9ccb0", "#c9c4ba", "#efe6d4", "#bfb39b", "#d8b48a"], "#8f6bb3", 0.45, 1.6),
    "deserto": (["#e3cda4", "#d8bd8e", "#ecdcbc", "#cfae7c", "#f1e6cf"], "#d9468f", 0.10, 0.5),
    "artdeco": (["#ffe3e0", "#bfe8e0", "#fff3c4", "#f7f7f2", "#ffc9b0", "#c9dff5"], "#d9468f", 0.25, 1.2),
    "vitoriano": (["#f0e3c0", "#b9cfd8", "#e8b4a0", "#c9d8b8", "#d8c8e0", "#fbf6ea"], "#e9b8c8", 0.15, 0.8),
    "toquio": (["#e4e4e0", "#cfd2d4", "#d8d0c4", "#bcc2c6", "#efece4", "#c4b8a8"], "#f3b7cf", 0.45, 0.8),
}

# prefixo de rua, avenida e serviços por idioma; nomes próprios inventados (nenhuma marca real)
GRUPOS = {
    "br-se": dict(idioma="pt-BR", moeda=("R$", 1), precos=1.1, policia="Polícia", rua="Rua {}", av="Avenida {}", hosp="Hospital {}", dp="Delegacia {}", hotel="Hotel {}",
        nomes=["das Palmeiras", "do Mirante", "das Acácias", "da Fonte", "do Sol", "dos Ipês", "da Ladeira", "da Praça", "das Flores", "do Cruzeiro", "da Alvorada", "dos Pinheiros", "do Comércio", "da Paz", "das Laranjeiras", "do Bosque"],
        lojas=dict(restaurant=["Restaurante Prato da Casa", "Cantina do Largo", "Restaurante Panela de Barro"], bar=["Boteco da Esquina", "Bar do Samba Bom", "Botequim da Ladeira"], bakery=["Padaria Pão Dourado", "Padaria Aurora", "Padaria da Praça"], cafe=["Café do Mirante", "Café Grão Claro"], clothing_store=["Moda da Avenida", "Roupas Sol e Mar", "Loja Trama Boa"], pharmacy=["Farmácia Boa Hora", "Drogaria do Largo"], supermarket=["Mercado Bom Dia", "Mercado da Vila"], bank=["Banco do Largo"], auto_repair=["Oficina Roda Viva"])),
    "br-ne": dict(base="br-se", precos=0.9, nomes=["do Sol", "dos Coqueiros", "da Maré", "das Jangadas", "do Farol", "da Rendeira", "do Cajueiro", "da Ladeira", "dos Navegantes", "da Conceição Velha", "do Mangue", "das Dunas", "da Ciranda", "do Mercado", "da Brisa", "dos Pescadores"],
        lojas=dict(restaurant=["Restaurante Maré Cheia", "Peixada do Farol", "Cozinha da Rendeira", "Restaurante Baião Bom"], bar=["Bar da Jangada", "Barraca Pé na Areia", "Bar Coco Verde"], bakery=["Tapiocaria da Praça", "Padaria Sol Nascente"], cafe=["Café Cajueiro"], clothing_store=["Rendas do Litoral", "Moda Brisa", "Chapéus do Sertão"])),
    "br-n": dict(base="br-se", precos=0.95, nomes=["do Rio", "das Seringueiras", "dos Igarapés", "da Samaúma", "do Açaí", "das Castanheiras", "do Porto", "da Vitória-Régia", "dos Botos", "da Ribeira", "do Buriti", "das Andirobas", "dos Remos", "da Várzea", "do Trapiche", "das Garças"],
        lojas=dict(restaurant=["Restaurante Tacacá da Tia", "Peixaria Rio Cheio", "Restaurante Tucupi", "Cozinha do Igarapé"], bar=["Bar do Trapiche", "Bar Boto Cor-de-Rosa"], bakery=["Padaria Cupuaçu", "Padaria do Porto"], cafe=["Café Regional da Ribeira"], clothing_store=["Moda Amazônia", "Redes e Roupas do Rio"])),
    "br-co": dict(base="br-se", nomes=["dos Ipês", "do Cerrado", "das Araras", "do Pequi", "dos Buritis", "da Boiada", "das Emas", "do Planalto", "da Seriema", "das Gabirobas", "do Lobo-Guará", "da Viola", "do Ribeirão", "das Veredas", "da Chapada", "dos Girassóis"],
        lojas=dict(restaurant=["Restaurante Pequi de Ouro", "Fogão da Fazenda", "Restaurante Vereda"], steakhouse=["Churrascaria Boi do Cerrado", "Espetinho da Praça"], bar=["Bar da Viola", "Pamonharia do Planalto"], bakery=["Padaria Ipê Amarelo", "Padaria Pão de Queijo Quente"], clothing_store=["Botas e Chapéus do Cerrado", "Moda Planalto"])),
    "br-s": dict(base="br-se", nomes=["das Araucárias", "do Pinhão", "da Serra", "das Hortênsias", "dos Imigrantes", "da Geada", "das Cerejeiras", "da Colônia", "da Gralha Azul", "do Chafariz", "das Camélias", "do Moinho", "dos Tropeiros", "da Ponte", "das Bromélias", "do Mirante"],
        lojas=dict(steakhouse=["Churrascaria Pinheiro Alto", "Churrascaria Fogo Lento"], restaurant=["Cantina da Colônia", "Restaurante Barreado Bom"], bar=["Cervejaria Gralha", "Bar do Pinhão"], bakery=["Confeitaria Cuca da Vó", "Padaria Trigo Novo"], cafe=["Café da Serra", "Café Colonial Hortênsia"], clothing_store=["Malhas da Serra", "Moda Sul"])),
    "es-sul": dict(idioma="es", moeda=("$", 260), precos=1.1, policia="Policía", rua="Calle {}", av="Avenida {}", hosp="Hospital {}", dp="Comisaría {}", hotel="Hotel {}",
        nomes=["de los Tilos", "del Puerto", "de la Luna", "del Arroyo", "de las Rosas", "del Molino", "de los Jacarandás", "del Tranvía", "de la Loma", "del Mercado", "de los Faroles", "del Sauce", "de la Ribera", "de las Artes", "del Sur", "de la Estación"],
        lojas=dict(steakhouse=["Parrilla Fuego Manso", "Parrilla El Quebracho", "Asador del Puerto"], cafe=["Café del Farol", "Café La Bordona"], bar=["Bar La Milonga", "Bodegón del Sur"], bakery=["Panadería La Espiga", "Medialunas del Barrio"], restaurant=["Pizzería La Porteña Nueva", "Empanadas del Sauce"], clothing_store=["Tienda Lana Fina", "Modas del Centro"], pharmacy=["Farmacia del Pueblo"], supermarket=["Almacén Don Ramiro", "Mercadito Sur"], bank=["Banco de la Ribera"], auto_repair=["Taller El Tornillo"])),
    "es-andes": dict(base="es-sul", precos=1.0, nomes=["de los Cóndores", "del Cerro", "de la Quebrada", "de los Alerces", "del Sol", "de la Vicuña", "del Mar", "de las Terrazas", "de los Molles", "del Mirador", "de la Cantuta", "del Viento", "de los Olivos", "de la Plata", "del Huerto", "de la Ermita"],
        lojas=dict(restaurant=["Cocina de la Costa", "Cevichería Ola Clara", "Picantería La Abuela", "Fuente de Soda Andes"], cafe=["Café Cordillera"], bar=["Bar El Cóndor"], bakery=["Panadería Trigal"], clothing_store=["Tejidos Alpaca Suave", "Modas Andinas"])),
    "es-caribe": dict(base="es-sul", precos=0.9, nomes=["de los Jazmines", "del Malecón Viejo", "de la Ceiba", "del Agave", "de los Nopales", "de la Marimba", "del Tambor", "de las Bugambilias", "de la Palma", "del Colibrí", "de la Fuente", "del Zócalo Chico", "de los Almendros", "de la Guayaba", "del Son", "de la Brisa"],
        lojas=dict(restaurant=["Taquería El Comal", "Fonda La Abuelita", "Cocina La Ceiba", "Paladar del Son"], cafe=["Café Colibrí"], bar=["Bar El Tambor", "Cantina La Marimba"], bakery=["Panadería Concha Dulce"], clothing_store=["Guayaberas del Puerto", "Rebozos y Modas"])),
    "es-es": dict(base="es-sul", moeda=("€", 0.16), precos=1.4, nomes=["de los Naranjos", "del Olivar", "de la Fuente", "del Reloj", "de los Artesanos", "de la Estrella", "del Almendro", "de los Libreros", "de la Rosa", "del Pozo", "del Jardín", "de la Muralla", "de las Cadenas", "del Teatro Viejo", "de los Plateros", "de la Paloma"],
        lojas=dict(restaurant=["Tapas La Tinaja", "Arrocería El Azafrán", "Mesón del Olivar"], bar=["Bodega La Aceituna", "Bar El Porrón"], cafe=["Café del Reloj"], bakery=["Churrería San Telmo Nuevo", "Horno de la Rosa"], clothing_store=["Moda Almendro", "Alpargatas del Sol"], supermarket=["Frutas del Mercado Chico"])),
    "pt-pt": dict(base="br-se", idioma="pt-PT", moeda=("€", 0.16), precos=1.2, dp="Esquadra {}", nomes=["do Alecrim Velho", "das Gaivotas", "dos Azulejos", "do Fado", "da Saudade", "das Sardinheiras", "do Cais", "da Calçada", "dos Navegadores", "do Limoeiro", "da Guitarra", "do Moinho", "das Varinas", "do Miradouro", "das Janelas Verdes Claras", "do Poço"],
        lojas=dict(restaurant=["Tasca do Bacalhau", "Marisqueira do Cais", "Taberna da Guitarra"], cafe=["Café da Calçada", "Pastelaria Nata Morna"], bakery=["Padaria do Miradouro", "Pastelaria Canela"], bar=["Bar do Fado Vadio", "Ginjinha da Esquina"], clothing_store=["Camisaria Azulejo", "Lenços e Modas"], supermarket=["Mercearia do Limoeiro"])),
    "en-us": dict(idioma="en", moeda=("US$", 0.18), precos=1.6, policia="Police", rua="{} Street", av="{} Avenue", hosp="{} Hospital", dp="{} Police Station", hotel="{} Hotel",
        nomes=["Maple", "Harbor", "Juniper", "Elm", "Sunset Hill", "Copper", "Willow", "Lantern", "Magnolia", "Foundry", "Cedar", "Orchard Row", "Sycamore", "Beacon", "Chestnut", "Riverbend"],
        lojas=dict(restaurant=["Blue Plate Diner", "Brick Oven Slices", "Golden Skillet Diner", "Noodle Corner"], cafe=["Daily Grind Coffee", "Corner Cup"], bar=["The Copper Tap", "Lantern Bar"], bakery=["Morning Bagels", "Sugar Loaf Bakery"], clothing_store=["Thread & Seam", "Main Street Outfitters"], pharmacy=["Beacon Pharmacy"], supermarket=["Corner Grocery", "Green Basket Market"], bank=["Harbor Savings Bank"], auto_repair=["Big Wrench Garage"])),
    "en-gb": dict(base="en-us", moeda=("£", 0.14), precos=1.6, rua="{} Road", av="{} Road", nomes=["Bramble", "Station", "Vicarage", "Mill", "Rosemary", "Chapel", "Foxglove", "Tanner", "Orchard", "Barley", "Kingfisher", "Weaver", "Primrose", "Cobbler", "Heron", "Bellmaker"],
        lojas=dict(restaurant=["The Golden Chippy", "Curry Lantern", "Sunday Roast House"], cafe=["The Copper Kettle", "Biscuit & Bean"], bar=["The Fox & Barrel", "The Merry Heron"], bakery=["Crumb & Co Bakery"], clothing_store=["Tweed Corner", "Weaver's Clothing"], pharmacy=["Primrose Chemist"], supermarket=["Barley Food Hall"])),
    "en-au": dict(base="en-us", moeda=("A$", 0.28), precos=1.5, nomes=["Banksia", "Wattle", "Kookaburra", "Coral", "Jarrah", "Lighthouse", "Bluegum", "Pelican", "Boomer", "Sandstone", "Bottlebrush", "Harbour", "Protea", "Tidewater", "Lorikeet", "Seagrass"],
        lojas=dict(restaurant=["Snapper & Chips", "Harbour Grill", "Laneway Noodles"], cafe=["Flat White Corner", "Wattle Café"], bar=["The Thirsty Pelican"], bakery=["Meat Pie Bakery", "Seagrass Bakery"], clothing_store=["Board & Shore Clothing", "Sandstone Outfitters"])),
    "fr": dict(idioma="fr", moeda=("€", 0.16), precos=1.6, policia="Police", rua="Rue {}", av="Avenue {}", hosp="Hôpital {}", dp="Commissariat {}", hotel="Hôtel {}",
        nomes=["des Lilas", "du Moulin", "de la Fontaine", "des Tilleuls", "du Marché", "des Glycines", "de l'Horloge", "des Peintres", "du Lavoir", "de la Lune", "des Marronniers", "du Pont Neuf Bleu", "des Artisans", "de l'Aube", "du Jardin", "des Hirondelles"],
        lojas=dict(restaurant=["Bistrot du Lavoir", "Brasserie des Tilleuls", "Crêperie de l'Aube"], cafe=["Café des Peintres", "Café de l'Horloge"], bakery=["Boulangerie du Moulin", "Pâtisserie Mirabelle", "Boulangerie Croûte d'Or"], bar=["Bar à Vin la Treille"], clothing_store=["Mode Glycine", "Atelier du Fil"], pharmacy=["Pharmacie des Lilas"], supermarket=["Épicerie du Coin", "Fromagerie du Jardin"], bank=["Banque de la Fontaine"], auto_repair=["Garage du Pont"])),
    "it": dict(idioma="it", moeda=("€", 0.16), precos=1.4, policia="Polizia", rua="Via {}", av="Viale {}", hosp="Ospedale {}", dp="Commissariato {}", hotel="Albergo {}",
        nomes=["dei Pini", "della Fontana", "degli Aranci", "del Forno", "delle Rose", "dei Vasai", "del Portico", "della Luna", "degli Ulivi", "del Gelsomino", "dei Mercanti", "della Torre Bassa", "del Pozzo", "delle Rondini", "dei Fiori", "del Melograno"],
        lojas=dict(restaurant=["Trattoria del Pozzo", "Osteria degli Ulivi", "Pizzeria Forno Vivo", "Trattoria Nonna Pina"], cafe=["Caffè del Portico", "Gelateria Melograno"], bakery=["Panificio delle Rose", "Pasticceria Luna"], bar=["Enoteca dei Mercanti"], clothing_store=["Sartoria Ago d'Oro", "Moda del Portico"], pharmacy=["Farmacia della Fontana"], supermarket=["Alimentari dei Fiori"], bank=["Banca del Portico"], auto_repair=["Officina Bullone"])),
    "nl": dict(idioma="nl", moeda=("€", 0.16), precos=1.5, policia="Politie", rua="{}straat", av="{}laan", hosp="{}ziekenhuis", dp="Politiebureau {}", hotel="Hotel {}",
        nomes=["Tulpen", "Molen", "Haring", "Linden", "Zilver", "Bakkers", "Fiets", "Reiger", "Wilgen", "Kaas", "Schippers", "Klaver", "Zwaan", "Appel", "Brouwers", "Duinen"],
        lojas=dict(restaurant=["Pannenkoekenhuis De Molen", "Eethuis De Reiger"], cafe=["Koffiehuis Zilver", "Café De Zwaan"], bakery=["Bakkerij Klaver", "Stroopwafelhuis"], bar=["Proeflokaal De Brouwer"], clothing_store=["Mode aan de Gracht", "Kleding Tulp"], pharmacy=["Apotheek Linden"], supermarket=["Kaaswinkel De Hoek", "Buurtmarkt Appel"], bank=["Zilverbank"], auto_repair=["Garage Ketting"])),
    "de": dict(idioma="de", moeda=("€", 0.16), precos=1.4, policia="Polizei", rua="{}straße", av="{}allee", hosp="Krankenhaus {}", dp="Polizeiwache {}", hotel="Hotel {}",
        nomes=["Linden", "Birken", "Mühlen", "Ahorn", "Garten", "Falken", "Kirsch", "Brunnen", "Eichen", "Spatzen", "Rosen", "Laternen", "Kastanien", "Ufer", "Bären", "Sonnen"],
        lojas=dict(restaurant=["Gasthaus zur Linde", "Imbiss Currywelle", "Wirtshaus Eiche"], cafe=["Café Spatz", "Kaffeehaus Laterne"], bakery=["Bäckerei Brezelglück", "Backstube Birke"], bar=["Kneipe zum Falken"], clothing_store=["Mode am Ufer", "Fadenwerk"], pharmacy=["Brunnen-Apotheke"], supermarket=["Markthalle Kirsch"], bank=["Lindenbank"], auto_repair=["Werkstatt Zahnrad"])),
    "ja": dict(idioma="ja", moeda=("¥", 27), precos=1.4, policia="Kobansho", rua="{}-dori", av="{} Odori", hosp="Hospital {}", dp="Koban {}", hotel="Hotel {}",
        nomes=["Sakura", "Momiji", "Tsubaki", "Hotaru", "Kawabe", "Matsuba", "Ajisai", "Tsuki", "Hinata", "Kaede", "Suzume", "Minato", "Yanagi", "Koi", "Ume", "Asagao"],
        lojas=dict(restaurant=["Ramen Hotaru", "Sushi Kawabe", "Udon Tsuki", "Tempura Matsuba"], cafe=["Kissaten Suzume", "Matcha Kaede"], bar=["Izakaya Koi", "Izakaya Lanterna Vermelha"], bakery=["Mochi Hinata", "Pan-ya Sakura"], clothing_store=["Yukata Ajisai", "Moda Momiji"], pharmacy=["Kusuri Ume"], supermarket=["Konbini Asagao", "Konbini Minato"], bank=["Banco Yanagi"], auto_repair=["Oficina Kaminari"])),
    "ar": dict(idioma="ar", moeda=("AED", 0.65), precos=1.5, policia="Shurta", rua="Rua {}", av="Avenida {}", hosp="Hospital {}", dp="Polícia {}", hotel="Hotel {}",
        nomes=["Al Nakheel", "Al Yasmin", "Al Bahr", "Al Qamar", "Al Zaytoun", "Al Wardah", "Al Noor", "Al Safsaf", "Al Marjan", "Al Rimal", "Al Hadiqa", "Al Fanar", "Al Nada", "Al Shams", "Al Rumman", "Al Waha"],
        lojas=dict(restaurant=["Restaurante Al Rumman", "Falafel Al Qamar", "Grelhados Al Waha", "Koshari Al Shams"], cafe=["Café Al Fanar", "Casa de Chá Al Nada"], bakery=["Padaria Pão Pita", "Doces Baklava Al Noor"], clothing_store=["Tecidos Al Harir", "Modas Al Wardah"], pharmacy=["Farmácia Al Yasmin"], supermarket=["Mercado Al Hadiqa", "Especiarias Al Safsaf"], bank=["Banco Al Marjan"], auto_repair=["Oficina Al Miftah"])),
}

_T = lambda n, t="tourist_attraction": (n, t)
FORMAS = {  # volumes em metros: caixa (l, p, alt), cilindro (r, alt), anel (rExt, rInt, alt); classe = acabamento
    "torre": [dict(r=9, alt=9, classe="monumento"), dict(r=3.6, alt=85, classe="monumento")],
    "ferro": [dict(l=40, p=40, alt=14, classe="ferro"), dict(l=25, p=25, alt=34, classe="ferro"), dict(l=13, p=13, alt=66, classe="ferro"), dict(l=6, p=6, alt=112, classe="ferro")],
    "estatua": [dict(r=8, alt=8, classe="monumento"), dict(r=2.6, alt=34, classe="monumento")],
    "obelisco": [dict(l=5, p=5, alt=58, classe="monumento"), dict(l=12, p=12, alt=3, classe="monumento")],
    "arco": [dict(l=30, p=16, alt=30, classe="monumento")],
    "igreja": [dict(l=22, p=40, alt=22, classe="catedral"), dict(r=7, alt=40, z=-12, classe="catedral")],
    "palacio": [dict(l=62, p=26, alt=15, classe="monumento"), dict(r=10, alt=27, classe="monumento")],
    "museu": [dict(l=48, p=30, alt=14, classe="monumento")],
    "caixa": [dict(l=66, p=22, alt=17, classe="vidro")],
    "vidro": [dict(l=30, p=30, alt=120, classe="vidro")],
    "agulha": [dict(l=36, p=36, alt=60, classe="vidro"), dict(l=22, p=22, alt=115, classe="vidro"), dict(l=9, p=9, alt=170, classe="vidro")],
    "gemeas": [dict(l=16, p=24, alt=92, x=-12, classe="vidro"), dict(l=16, p=24, alt=92, x=12, classe="vidro"), dict(l=70, p=40, alt=7, z=40, classe="monumento")],
    "castelo": [dict(l=52, p=36, alt=13, classe="monumento")] + [dict(r=5, alt=21, x=x, z=z, classe="monumento") for x in (-24, 24) for z in (-16, 16)],
    "coliseu": [dict(anel=[36, 25], alt=20, classe="monumento")],
    "estadio": [dict(anel=[62, 42], alt=24, classe="estadio")],
    "piramide": [dict(l=70 - 13 * i, p=70 - 13 * i, alt=8 * (i + 1), classe="monumento") for i in range(5)],
    "velas": [dict(l=60, p=44, alt=5, classe="monumento")] + [dict(l=12, p=30 - 4 * i, alt=14 + 7 * i, x=-20 + 14 * i, classe="monumento") for i in range(4)],
    "mercado": [dict(l=58, p=38, alt=12, classe="mercado")],
    "forte": [dict(anel=[24, 12], alt=9, classe="monumento"), dict(r=5, alt=22, classe="monumento")],
    "chamines": [dict(l=48, p=26, alt=24, classe="oficinas"), dict(r=4, alt=60, x=-16, z=20, classe="chamine"), dict(r=4, alt=60, x=16, z=20, classe="chamine")],
}
FORMAS["farol"] = [dict(r=4.5, alt=26, classe="monumento"), dict(l=18, p=12, alt=6, x=14, classe="monumento")]

CIDADES = []
def C(id, nome, estado, pais, centro, grupo, estilo, clima, fuso, aeros, bairros, marcos, avenidas, **mais):
    CIDADES.append(dict(id=id, nome=nome, estado=estado, pais=pais, centro=centro, grupo=grupo, estilo=estilo, clima=clima, fuso=fuso, aeros=aeros, bairros=bairros, marcos=marcos, avenidas=avenidas, mao="direita", **mais) if "mao" not in mais
                   else dict(id=id, nome=nome, estado=estado, pais=pais, centro=centro, grupo=grupo, estilo=estilo, clima=clima, fuso=fuso, aeros=aeros, bairros=bairros, marcos=marcos, avenidas=avenidas, **mais))

# ---------------------------------------------------------------- Brasil
C("rio-de-janeiro", "Rio de Janeiro", "RJ", "Brasil", (-22.9035, -43.1772), "br-se", "tropical", "tropical", -3,
  [("Aeroporto do Galeão", "GIG", "Rio de Janeiro", "Ilha do Governador", -22.8090, -43.2506), ("Aeroporto Santos Dumont", "SDU", "Rio de Janeiro", "Centro, junto à baía", -22.9105, -43.1631)],
  ["Centro|-22.9035|-43.1772|torre8-22", "Lapa|-22.9133|-43.1800|sobrado", "Botafogo|-22.9490|-43.1840|predio6-14", "Copacabana|-22.9700|-43.1850|predio8-13", "Ipanema|-22.9838|-43.2045|predio6-12", "Tijuca|-22.9250|-43.2330|predio4-12", "São Cristóvão|-22.8990|-43.2220|misto", "Bonsucesso|-22.8640|-43.2540|misto", "Santa Teresa|-22.9210|-43.1880|sobrado"],
  [("Cristo no Morro", "tourist_attraction", -22.9519, -43.2105, "estatua"), ("Arcos da Lapa", "tourist_attraction", -22.9130, -43.1797, "museu"), ("Estádio da Zona Norte", "stadium", -22.9122, -43.2302, "estadio"), ("Igreja da Candelária", "church", -22.9009, -43.1777, "igreja")],
  ["Linha Vermelha", "Avenida Brasil", "Avenida Presidente Vargas", "Avenida Atlântica", "Avenida Rio Branco", "Praia de Botafogo", "Avenida Maracanã"])
C("sao-paulo", "São Paulo", "SP", "Brasil", (-23.5505, -46.6333), "br-se", "metropole", "subtropical", -3,
  [("Aeroporto de Congonhas", "CGH", "São Paulo", "zona sul, dentro da cidade", -23.6266, -46.6556), ("Aeroporto de Guarulhos", "GRU", "Guarulhos", "Grande São Paulo, a nordeste", -23.4356, -46.4731)],
  ["Sé|-23.5505|-46.6333|predio6-20", "República|-23.5440|-46.6420|torre10-26", "Bela Vista|-23.5610|-46.6470|predio6-18", "Jardins|-23.5670|-46.6640|torre10-22", "Liberdade|-23.5600|-46.6340|predio5-14", "Vila Mariana|-23.5890|-46.6340|torre8-20", "Moema|-23.6010|-46.6640|torre12-24", "Brás|-23.5450|-46.6160|galpao", "Pinheiros|-23.5660|-46.7010|torre8-22"],
  [("Catedral da Sé", "church", -23.5513, -46.6343, "igreja"), ("Museu do Vão Livre", "museum", -23.5614, -46.6559, "caixa"), ("Mercado Municipal", "supermarket", -23.5417, -46.6296, "mercado"), ("Edifício do Mirante", "tourist_attraction", -23.5455, -46.6440, "vidro")],
  ["Avenida 23 de Maio", "Avenida Paulista", "Rua da Consolação", "Avenida Brigadeiro Luís Antônio", "Avenida Ibirapuera", "Avenida do Estado", "Avenida Rebouças"])
C("salvador", "Salvador", "BA", "Brasil", (-12.9731, -38.5108), "br-ne", "colonial", "tropical", -3,
  [("Aeroporto de Salvador", "SSA", "Salvador", "ao norte, longe do centro histórico", -12.9086, -38.3225)],
  ["Pelourinho|-12.9718|-38.5085|sobrado", "Barra|-13.0050|-38.5270|predio5-12", "Graça|-12.9970|-38.5210|torre10-22", "Rio Vermelho|-13.0110|-38.4900|sobrado", "Pituba|-13.0010|-38.4580|torre8-18", "Itapuã|-12.9400|-38.3600|casa", "Brotas|-12.9870|-38.4950|misto", "Imbuí|-12.9690|-38.4330|predio6-14"],
  [("Farol da Barra", "tourist_attraction", -13.0102, -38.5329, "farol"), ("Elevador da Cidade Alta", "tourist_attraction", -12.9743, -38.5131, "obelisco"), ("Igreja do Largo", "church", -12.9733, -38.5086, "igreja"), ("Mercado do Cais", "supermarket", -12.9729, -38.5146, "mercado")],
  ["Avenida Luís Viana", "Avenida Octávio Mangabeira", "Avenida Sete de Setembro", "Avenida Tancredo Neves", "Avenida Contorno", "Avenida Vasco da Gama"], sotaque="baiano")
C("manaus", "Manaus", "AM", "Brasil", (-3.1303, -60.0233), "br-n", "tropical", "equatorial", -4,
  [("Aeroporto Eduardo Gomes", "MAO", "Manaus", "zona oeste, região do Tarumã", -3.0386, -60.0497)],
  ["Centro|-3.1330|-60.0220|sobrado", "Adrianópolis|-3.1010|-60.0100|torre8-20", "Ponta Negra|-3.0640|-60.0980|torre12-22", "Compensa|-3.1010|-60.0560|casa", "Flores|-3.0630|-60.0120|casa", "Cachoeirinha|-3.1200|-60.0070|sobrado", "Alvorada|-3.0760|-60.0440|casa"],
  [("Teatro da Borracha", "museum", -3.1303, -60.0233, "palacio"), ("Mercado do Porto", "supermarket", -3.1399, -60.0236, "mercado"), ("Arena da Floresta", "stadium", -3.0833, -60.0281, "estadio")],
  ["Avenida Torquato Tapajós", "Avenida Constantino Nery", "Avenida Djalma Batista", "Avenida Eduardo Ribeiro", "Avenida Coronel Teixeira", "Avenida Brasil"], sotaque="amazonense")
C("brasilia", "Brasília", "DF", "Brasil", (-15.7942, -47.8822), "br-co", "planalto", "tropical de altitude", -3,
  [("Aeroporto de Brasília", "BSB", "Brasília", "ao sul do Plano Piloto", -15.8697, -47.9172)],
  ["Setor Hoteleiro|-15.7900|-47.8850|torre10-18", "Asa Sul|-15.8130|-47.8980|predio6-6", "Asa Norte|-15.7640|-47.8830|predio6-6", "Esplanada|-15.7980|-47.8680|predio9-9", "Lago Sul|-15.8400|-47.8750|casa", "Sudoeste|-15.7980|-47.9250|predio6-6", "Cruzeiro|-15.7900|-47.9400|sobrado", "Lago Norte|-15.7400|-47.8500|casa"],
  [("Palácio das Duas Torres", "tourist_attraction", -15.7997, -47.8644, "gemeas"), ("Catedral de Vidro", "church", -15.7983, -47.8755, "igreja"), ("Torre de TV", "tourist_attraction", -15.7906, -47.8928, "ferro"), ("Estádio do Planalto", "stadium", -15.7835, -47.8992, "estadio")],
  ["Eixo Rodoviário Sul", "Eixo Monumental", "Avenida W3 Sul", "Avenida L2 Norte", "Avenida das Nações", "Eixo Rodoviário Norte"])
C("curitiba", "Curitiba", "PR", "Brasil", (-25.4296, -49.2713), "br-s", "araucaria", "temperado", -3,
  [("Aeroporto Afonso Pena", "CWB", "São José dos Pinhais", "a sudeste, em outro município", -25.5327, -49.1758)],
  ["Centro|-25.4310|-49.2690|torre8-20", "Batel|-25.4420|-49.2880|torre8-20", "São Francisco|-25.4240|-49.2750|sobrado", "Centro Cívico|-25.4160|-49.2680|predio8-14", "Água Verde|-25.4530|-49.2820|torre8-18", "Boqueirão|-25.5000|-49.2430|casa", "Santa Felicidade|-25.4020|-49.3300|casa", "Jardim das Américas|-25.4570|-49.2290|casa"],
  [("Estufa do Jardim", "tourist_attraction", -25.4420, -49.2385, "palacio"), ("Museu do Olho", "museum", -25.4100, -49.2670, "caixa"), ("Catedral do Largo", "church", -25.4287, -49.2720, "igreja"), ("Torre Panorâmica", "tourist_attraction", -25.4243, -49.2946, "torre")],
  ["Avenida das Torres", "Avenida Sete de Setembro", "Rua XV de Novembro", "Avenida Batel", "Avenida Cândido de Abreu", "Avenida Marechal Floriano"], sotaque="paranaense")
C("florianopolis", "Florianópolis", "SC", "Brasil", (-27.5969, -48.5495), "br-s", "pastel", "subtropical", -3,
  [("Aeroporto Hercílio Luz", "FLN", "Florianópolis", "sul da ilha", -27.6703, -48.5525)],
  ["Centro|-27.5960|-48.5490|torre8-16", "Trindade|-27.5880|-48.5220|predio4-10", "Lagoa da Conceição|-27.6040|-48.4660|casa", "Campeche|-27.6700|-48.4870|casa", "Estreito|-27.5900|-48.5780|predio5-14", "Agronômica|-27.5790|-48.5350|torre8-16", "Saco dos Limões|-27.6100|-48.5330|casa"],
  [("Ponte Velha: Mirante", "tourist_attraction", -27.5935, -48.5600, "ferro"), ("Catedral da Praça", "church", -27.5960, -48.5487, "igreja"), ("Mercado da Ilha", "supermarket", -27.5974, -48.5527, "mercado")],
  ["Avenida Diomício Freitas", "Avenida Beira-Mar Norte", "Avenida Mauro Ramos", "Rua Bocaiúva", "Avenida das Rendeiras", "Avenida Pequeno Príncipe"], sotaque="manezinho")
C("fortaleza", "Fortaleza", "CE", "Brasil", (-3.7275, -38.5270), "br-ne", "colonial", "tropical", -3,
  [("Aeroporto Pinto Martins", "FOR", "Fortaleza", "ao sul do centro, dentro da cidade", -3.7763, -38.5326)],
  ["Centro|-3.7275|-38.5270|sobrado", "Praia de Iracema|-3.7210|-38.5130|predio5-14", "Meireles|-3.7260|-38.4970|torre12-24", "Aldeota|-3.7400|-38.5010|torre12-24", "Benfica|-3.7440|-38.5380|sobrado", "Fátima|-3.7510|-38.5270|predio5-12", "Papicu|-3.7380|-38.4800|torre8-18", "Montese|-3.7650|-38.5450|misto"],
  [("Catedral Gótica", "church", -3.7257, -38.5258, "igreja"), ("Centro Cultural do Mar", "museum", -3.7217, -38.5205, "museu"), ("Forte da Praia", "tourist_attraction", -3.7236, -38.5245, "forte"), ("Mercado Central", "supermarket", -3.7243, -38.5266, "mercado")],
  ["Avenida Senador Carlos Jereissati", "Avenida Beira-Mar", "Avenida Santos Dumont", "Avenida Dom Luís", "Avenida da Universidade", "Avenida Aguanambi"], sotaque="cearense")
C("recife", "Recife", "PE", "Brasil", (-8.0631, -34.8711), "br-ne", "colonial", "tropical", -3,
  [("Aeroporto dos Guararapes", "REC", "Recife", "zona sul, perto de Boa Viagem", -8.1265, -34.9236)],
  ["Recife Antigo|-8.0630|-34.8715|sobrado", "Boa Vista|-8.0600|-34.8880|predio4-12", "Boa Viagem|-8.1200|-34.8990|torre15-30", "Pina|-8.0930|-34.8830|torre10-26", "Derby|-8.0560|-34.8990|predio6-16", "Afogados|-8.0760|-34.9080|misto", "Imbiribeira|-8.1080|-34.9130|galpao", "Casa Forte|-8.0330|-34.9180|torre12-24"],
  [("Marco do Porto", "tourist_attraction", -8.0631, -34.8711, "obelisco"), ("Palácio da Praça", "museum", -8.0605, -34.8775, "palacio"), ("Mercado de São José", "supermarket", -8.0685, -34.8776, "mercado"), ("Basílica do Carmo", "church", -8.0655, -34.8790, "igreja")],
  ["Avenida Mascarenhas de Moraes", "Avenida Boa Viagem", "Avenida Conde da Boa Vista", "Avenida Agamenon Magalhães", "Rua da Aurora", "Avenida Domingos Ferreira"], sotaque="pernambucano")
C("belem", "Belém", "PA", "Brasil", (-1.4550, -48.5030), "br-n", "colonial", "equatorial", -3,
  [("Aeroporto Val-de-Cans", "BEL", "Belém", "zona norte, junto à baía", -1.3792, -48.4763)],
  ["Cidade Velha|-1.4590|-48.5050|sobrado", "Campina|-1.4530|-48.4980|predio4-12", "Nazaré|-1.4530|-48.4840|torre10-24", "Umarizal|-1.4430|-48.4860|torre15-30", "Marco|-1.4370|-48.4600|casa", "Pedreira|-1.4270|-48.4700|casa", "Guamá|-1.4700|-48.4640|casa"],
  [("Mercado do Peso", "supermarket", -1.4524, -48.5037, "mercado"), ("Teatro da Praça", "museum", -1.4536, -48.4931, "palacio"), ("Basílica de Nazaré", "church", -1.4527, -48.4800, "igreja"), ("Forte do Presépio", "tourist_attraction", -1.4545, -48.5056, "forte")],
  ["Avenida Júlio César", "Avenida Presidente Vargas", "Avenida Nazaré", "Avenida Almirante Barroso", "Avenida Visconde de Souza Franco", "Avenida Pedro Álvares Cabral"], sotaque="paraense")
C("goiania", "Goiânia", "GO", "Brasil", (-16.6799, -49.2550), "br-co", "planalto", "tropical", -3,
  [("Aeroporto Santa Genoveva", "GYN", "Goiânia", "zona nordeste", -16.6296, -49.2207)],
  ["Setor Central|-16.6750|-49.2560|predio5-14", "Setor Oeste|-16.6850|-49.2700|torre10-24", "Setor Bueno|-16.7000|-49.2740|torre15-30", "Setor Marista|-16.7000|-49.2600|torre12-26", "Campinas|-16.6720|-49.2900|sobrado", "Jardim Goiás|-16.7030|-49.2350|torre12-28", "Vila Nova|-16.6680|-49.2350|casa"],
  [("Monumento das Três Raças", "tourist_attraction", -16.6799, -49.2550, "obelisco"), ("Teatro Art Déco", "museum", -16.6700, -49.2560, "palacio"), ("Estádio da Serra", "stadium", -16.6990, -49.2340, "estadio")],
  ["Avenida Santos Dumont", "Avenida Goiás", "Avenida 85", "Avenida Anhanguera", "Avenida T-63", "Avenida Tocantins"], sotaque="goiano")
C("vitoria", "Vitória", "ES", "Brasil", (-20.3196, -40.3376), "br-se", "tropical", "tropical", -3,
  [("Aeroporto de Vitória", "VIX", "Vitória", "zona norte, em Goiabeiras", -20.2581, -40.2864)],
  ["Centro|-20.3196|-40.3376|predio5-14", "Praia do Canto|-20.2990|-40.2920|torre10-20", "Jardim da Penha|-20.2830|-40.2960|predio4-4", "Jardim Camburi|-20.2600|-40.2680|predio4-14", "Enseada do Suá|-20.3130|-40.2920|torre12-22", "Praia da Costa|-20.3330|-40.2830|torre12-24", "Maruípe|-20.2990|-40.3160|casa"],
  [("Palácio da Escadaria", "museum", -20.3217, -40.3393, "palacio"), ("Convento do Morro", "church", -20.3293, -40.2872, "igreja"), ("Catedral da Ilha", "church", -20.3196, -40.3372, "igreja")],
  ["Avenida Fernando Ferrari", "Avenida Dante Michelini", "Avenida Nossa Senhora da Penha", "Avenida Vitória", "Avenida Beira-Mar", "Avenida Maruípe"], sotaque="capixaba")
C("foz-do-iguacu", "Foz do Iguaçu", "PR", "Brasil", (-25.5427, -54.5878), "br-s", "araucaria", "subtropical", -3,
  [("Aeroporto das Cataratas", "IGU", "Foz do Iguaçu", "ao sul, no caminho das cataratas", -25.6003, -54.4850)],
  ["Centro|-25.5427|-54.5878|predio4-14", "Vila Portes|-25.5110|-54.5960|sobrado", "Porto Meira|-25.5800|-54.5820|casa", "Vila Yolanda|-25.5580|-54.5770|predio3-10", "Morumbi|-25.5300|-54.5500|casa", "Jardim São Paulo|-25.5450|-54.5450|casa"],
  [("Marco das Três Fronteiras", "tourist_attraction", -25.5905, -54.5915, "obelisco"), ("Templo da Colina", "tourist_attraction", -25.5140, -54.5700, "palacio"), ("Catedral do Oeste", "church", -25.5400, -54.5850, "igreja")],
  ["Avenida das Cataratas", "Avenida Brasil", "Avenida Jorge Schimmelpfeng", "Avenida Juscelino Kubitschek", "Avenida Paraná", "Avenida Tancredo Neves"], sotaque="paranaense")
C("sao-luis", "São Luís", "MA", "Brasil", (-2.5297, -44.3028), "br-ne", "colonial", "equatorial", -3,
  [("Aeroporto Cunha Machado", "SLZ", "São Luís", "no Tirirical, a sudeste", -2.5854, -44.2341)],
  ["Praia Grande|-2.5290|-44.3060|sobrado", "Centro|-2.5320|-44.2990|sobrado", "São Francisco|-2.5130|-44.3040|predio4-12", "Renascença|-2.5030|-44.2850|torre10-20", "Calhau|-2.4900|-44.2650|torre8-16", "João Paulo|-2.5500|-44.2750|casa", "Anil|-2.5450|-44.2400|casa"],
  [("Palácio dos Azulejos", "museum", -2.5275, -44.3075, "palacio"), ("Igreja da Sé", "church", -2.5282, -44.3056, "igreja"), ("Mercado das Tulhas", "supermarket", -2.5305, -44.3064, "mercado")],
  ["Avenida dos Franceses", "Avenida Beira-Mar", "Avenida Litorânea", "Avenida Colares Moreira", "Avenida dos Holandeses", "Rua Grande"], sotaque="maranhense")
# ---------------------------------------------------------------- América Latina
C("buenos-aires", "Buenos Aires", "", "Argentina", (-34.6083, -58.3712), "es-sul", "rioplatense", "temperado", -3,
  [("Aeroparque Jorge Newbery", "AEP", "Buenos Aires", "Palermo, à beira do rio", -34.5592, -58.4156), ("Aeropuerto de Ezeiza", "EZE", "Ezeiza", "Grande Buenos Aires, a sudoeste", -34.8222, -58.5358)],
  ["Monserrat|-34.6120|-58.3800|predio6-10", "San Nicolás|-34.6040|-58.3800|torre8-20", "San Telmo|-34.6210|-58.3730|sobrado", "La Boca|-34.6350|-58.3630|sobrado", "Recoleta|-34.5880|-58.3940|predio7-12", "Palermo|-34.5800|-58.4250|misto", "Puerto Madero|-34.6110|-58.3620|torre15-35", "Balvanera|-34.6090|-58.4040|predio5-10", "Belgrano|-34.5620|-58.4560|torre8-20"],
  [("Obelisco", "tourist_attraction", -34.6037, -58.3816, "obelisco"), ("Casa Rosa do Governo", "tourist_attraction", -34.6081, -58.3703, "palacio"), ("Teatro da Ópera", "museum", -34.6010, -58.3831, "museu"), ("Estádio do Riachuelo", "stadium", -34.6356, -58.3648, "estadio")],
  ["Avenida Costanera", "Avenida 9 de Julio", "Avenida Corrientes", "Avenida de Mayo", "Avenida Santa Fe", "Avenida del Libertador", "Avenida Rivadavia"])
C("montevideu", "Montevidéu", "", "Uruguai", (-34.9059, -56.1997), "es-sul", "rioplatense", "temperado", -3,
  [("Aeropuerto de Carrasco", "MVD", "Canelones", "a leste, fora da cidade", -34.8384, -56.0308)],
  ["Ciudad Vieja|-34.9070|-56.2050|sobrado", "Centro|-34.9050|-56.1910|predio5-12", "Pocitos|-34.9110|-56.1500|torre8-12", "Punta Carretas|-34.9210|-56.1590|torre8-12", "Tres Cruces|-34.8940|-56.1650|misto", "Malvín|-34.8950|-56.1050|casa", "Carrasco|-34.8850|-56.0560|casa", "Buceo|-34.9000|-56.1300|misto"],
  [("Palácio Salvo da Praça", "tourist_attraction", -34.9060, -56.1996, "castelo"), ("Estádio do Parque", "stadium", -34.8945, -56.1528, "estadio"), ("Mercado do Porto", "supermarket", -34.9059, -56.2118, "mercado")],
  ["Avenida Italia", "Rambla", "Avenida 18 de Julio", "Bulevar Artigas", "Avenida Rivera", "Bulevar España"], moeda=("$U", 7.2))
C("santiago", "Santiago", "", "Chile", (-33.4378, -70.6504), "es-andes", "metropole", "mediterrâneo", -4,
  [("Aeropuerto Arturo Merino Benítez", "SCL", "Pudahuel", "a noroeste, fora da cidade", -33.3930, -70.7858)],
  ["Centro|-33.4410|-70.6530|predio6-18", "Bellavista|-33.4330|-70.6350|sobrado", "Providencia|-33.4270|-70.6150|torre8-20", "Las Condes|-33.4130|-70.5800|torre15-35", "Ñuñoa|-33.4560|-70.5970|misto", "Estación Central|-33.4520|-70.6800|misto", "Quinta Normal|-33.4400|-70.7000|casa", "Pudahuel|-33.4400|-70.7500|casa"],
  [("Torre Espelhada", "tourist_attraction", -33.4174, -70.6063, "agulha"), ("Palácio da Moeda", "tourist_attraction", -33.4430, -70.6539, "palacio"), ("Catedral da Praça de Armas", "church", -33.4376, -70.6515, "igreja")],
  ["Costanera Norte", "Alameda", "Avenida Providencia", "Avenida Vicuña Mackenna", "Avenida Matta", "Avenida Apoquindo"], moeda=("$", 170))
C("lima", "Lima", "", "Peru", (-12.0464, -77.0428), "es-andes", "mediterraneo", "árido ameno", -5,
  [("Aeropuerto Jorge Chávez", "LIM", "Callao", "no Callao, a oeste", -12.0219, -77.1143)],
  ["Cercado|-12.0464|-77.0300|sobrado", "Miraflores|-12.1210|-77.0300|torre8-18", "Barranco|-12.1490|-77.0210|sobrado", "San Isidro|-12.0970|-77.0360|torre10-24", "Pueblo Libre|-12.0740|-77.0630|casa", "La Perla|-12.0700|-77.1080|casa", "Callao|-12.0600|-77.1300|misto", "La Victoria|-12.0680|-77.0160|misto"],
  [("Catedral da Plaza", "church", -12.0467, -77.0299, "igreja"), ("Pirâmide de Adobe", "tourist_attraction", -12.1111, -77.0337, "piramide"), ("Farol do Malecón", "tourist_attraction", -12.1239, -77.0405, "farol")],
  ["Avenida Elmer Faucett", "Avenida Arequipa", "Avenida La Marina", "Avenida Javier Prado", "Malecón de la Costa", "Avenida Brasil"], moeda=("S/", 0.65))
C("cidade-do-mexico", "Cidade do México", "", "México", (19.4326, -99.1332), "es-caribe", "colonial", "subtropical de altitude", -6,
  [("Aeropuerto Benito Juárez", "MEX", "Cidade do México", "a leste, dentro da cidade", 19.4361, -99.0719)],
  ["Centro Histórico|19.4326|-99.1332|predio3-7", "Roma Norte|19.4190|-99.1620|predio3-7", "Condesa|19.4120|-99.1740|predio4-9", "Juárez|19.4270|-99.1600|torre10-30", "Polanco|19.4330|-99.1950|torre8-20", "Doctores|19.4180|-99.1430|misto", "Tepito|19.4440|-99.1240|sobrado", "Coyoacán|19.3500|-99.1620|casa", "Jardín Balbuena|19.4200|-99.1060|casa"],
  [("Catedral do Zócalo", "church", 19.4344, -99.1331, "igreja"), ("Coluna do Anjo", "tourist_attraction", 19.4270, -99.1677, "estatua"), ("Palácio de Mármore", "museum", 19.4352, -99.1412, "palacio"), ("Torre Latina", "tourist_attraction", 19.4339, -99.1406, "agulha")],
  ["Circuito Interior", "Paseo de la Reforma", "Avenida Insurgentes", "Avenida Juárez", "Eje Central", "Avenida Chapultepec"], moeda=("$", 3.3))
C("havana", "Havana", "", "Cuba", (23.1367, -82.3589), "es-caribe", "colonial", "tropical", -5,
  [("Aeropuerto José Martí", "HAV", "Boyeros", "ao sul, fora da cidade", 22.9892, -82.4091)],
  ["Habana Vieja|23.1370|-82.3520|sobrado", "Centro Habana|23.1370|-82.3660|predio3-5", "Vedado|23.1370|-82.3930|predio4-14", "Miramar|23.1180|-82.4230|casa", "Cerro|23.1090|-82.3770|sobrado", "Regla|23.1250|-82.3320|casa", "Boyeros|23.0100|-82.4000|casa"],
  [("Capitólio", "tourist_attraction", 23.1353, -82.3594, "palacio"), ("Farol do Morro", "tourist_attraction", 23.1505, -82.3567, "farol"), ("Catedral da Praça Velha", "church", 23.1412, -82.3518, "igreja"), ("Hotel do Malecón", "tourist_attraction", 23.1424, -82.3806, "castelo")],
  ["Avenida Rancho Boyeros", "Malecón", "Paseo del Prado", "Calle 23", "Avenida de los Presidentes", "Quinta Avenida"], moeda=("$", 4.3))
# ---------------------------------------------------------------- Estados Unidos
C("nova-york", "Nova York", "NY", "Estados Unidos", (40.7580, -73.9855), "en-us", "tijolo", "temperado", -5,
  [("LaGuardia Airport", "LGA", "Nova York", "Queens, junto à baía", 40.7769, -73.8740), ("John F. Kennedy Airport", "JFK", "Nova York", "Queens, ao sul", 40.6413, -73.7781), ("Newark Liberty Airport", "EWR", "Newark", "Nova Jersey", 40.6895, -74.1745)],
  ["Midtown|40.7549|-73.9840|torre20-45", "Upper West Side|40.7870|-73.9754|predio6-16", "Upper East Side|40.7736|-73.9566|predio6-20", "Chelsea|40.7465|-74.0014|predio5-14", "Greenwich Village|40.7336|-74.0027|sobrado", "Harlem|40.8116|-73.9465|sobrado", "Long Island City|40.7447|-73.9485|torre10-30", "Astoria|40.7644|-73.9235|sobrado", "Jackson Heights|40.7557|-73.8831|predio4-6", "Williamsburg|40.7081|-73.9571|galpao"],
  [("Torre do Império", "tourist_attraction", 40.7484, -73.9857, "agulha"), ("Museu do Parque", "museum", 40.7794, -73.9632, "museu"), ("Catedral da Quinta Avenida", "church", 40.7585, -73.9760, "igreja"), ("Arranha-céu da Praça", "tourist_attraction", 40.7587, -73.9787, "vidro")],
  ["Grand Central Parkway", "Broadway", "Fifth Avenue", "Seventh Avenue", "42nd Street", "Queens Boulevard", "Park Avenue"])
C("miami", "Miami", "FL", "Estados Unidos", (25.7743, -80.1937), "en-us", "artdeco", "tropical", -5,
  [("Miami International Airport", "MIA", "Miami-Dade", "a oeste do centro", 25.7959, -80.2870)],
  ["Downtown|25.7743|-80.1937|torre15-40", "Brickell|25.7601|-80.1951|torre20-45", "Little Havana|25.7656|-80.2195|casa", "Wynwood|25.8010|-80.1990|galpao", "South Beach|25.7826|-80.1341|predio3-6", "Coconut Grove|25.7280|-80.2430|casa", "Allapattah|25.8140|-80.2240|misto", "Edgewater|25.8030|-80.1880|torre15-35"],
  [("Torre da Liberdade", "museum", 25.7803, -80.1897, "castelo"), ("Hotel Art Déco", "tourist_attraction", 25.7801, -80.1303, "gemeas"), ("Estádio do Leste", "stadium", 25.7781, -80.2197, "estadio")],
  ["Dolphin Expressway", "Biscayne Boulevard", "Ocean Drive", "Calle Ocho", "Flagler Street", "Collins Avenue"])
C("las-vegas", "Las Vegas", "NV", "Estados Unidos", (36.1147, -115.1728), "en-us", "deserto", "desértico", -8,
  [("Harry Reid Airport", "LAS", "Paradise", "ao lado da avenida dos hotéis", 36.0840, -115.1537)],
  ["The Strip|36.1147|-115.1728|torre15-40", "Paradise|36.0970|-115.1370|casa", "Downtown|36.1699|-115.1420|predio3-14", "Arts District|36.1570|-115.1530|galpao", "Chinatown|36.1260|-115.1970|misto", "Winchester|36.1360|-115.1300|casa", "Spring Valley|36.1080|-115.2220|casa"],
  [("Torre de Ferro do Hotel", "tourist_attraction", 36.1125, -115.1707, "ferro"), ("Pirâmide do Deserto", "tourist_attraction", 36.0955, -115.1761, "piramide"), ("Torre Estratosférica", "tourist_attraction", 36.1475, -115.1556, "torre"), ("Castelo dos Jogos", "tourist_attraction", 36.0988, -115.1754, "castelo")],
  ["Tropicana Avenue", "Las Vegas Boulevard", "Flamingo Road", "Sahara Avenue", "Fremont Street", "Paradise Road"])
C("sao-francisco", "São Francisco", "CA", "Estados Unidos", (37.7793, -122.4193), "en-us", "vitoriano", "mediterrâneo", -8,
  [("San Francisco Airport", "SFO", "San Mateo", "ao sul, junto à baía", 37.6189, -122.3750)],
  ["Civic Center|37.7793|-122.4193|predio5-12", "Financial District|37.7946|-122.3999|torre20-45", "North Beach|37.8061|-122.4103|sobrado", "Mission District|37.7599|-122.4148|sobrado", "Haight-Ashbury|37.7692|-122.4481|sobrado", "Castro|37.7609|-122.4350|sobrado", "Marina|37.8030|-122.4360|sobrado", "Bayview|37.7300|-122.3880|galpao", "Daly City|37.6880|-122.4600|casa"],
  [("Pirâmide de Vidro", "tourist_attraction", 37.7952, -122.4028, "agulha"), ("Prefeitura da Cúpula", "tourist_attraction", 37.7793, -122.4193, "palacio"), ("Torre da Colina", "tourist_attraction", 37.8024, -122.4058, "torre")],
  ["Bayshore Freeway", "Market Street", "Van Ness Avenue", "The Embarcadero", "Lombard Street", "Geary Boulevard"])
C("los-angeles", "Los Angeles", "CA", "Estados Unidos", (34.0537, -118.2428), "en-us", "deserto", "mediterrâneo", -8,
  [("Los Angeles Airport", "LAX", "Los Angeles", "a sudoeste, junto ao mar", 33.9425, -118.4081)],
  ["Downtown|34.0450|-118.2520|torre12-40", "Hollywood|34.0980|-118.3290|misto", "Koreatown|34.0618|-118.3000|predio4-14", "Beverly Hills|34.0736|-118.4004|casa", "Venice|33.9900|-118.4600|casa", "Santa Mônica|34.0195|-118.4912|predio3-8", "Inglewood|33.9617|-118.3531|casa", "Culver City|34.0211|-118.3965|misto", "Boyle Heights|34.0340|-118.2050|casa"],
  [("Prefeitura Branca", "tourist_attraction", 34.0537, -118.2428, "agulha"), ("Observatório da Colina", "museum", 34.1184, -118.3004, "palacio"), ("Estádio das Palmeiras", "stadium", 34.0141, -118.2879, "estadio"), ("Salão das Velas", "museum", 34.0553, -118.2498, "velas")],
  ["Century Freeway", "Sunset Boulevard", "Wilshire Boulevard", "Hollywood Boulevard", "Santa Monica Boulevard", "Figueroa Street"])
# ---------------------------------------------------------------- Europa
C("lisboa", "Lisboa", "", "Portugal", (38.7078, -9.1366), "pt-pt", "pastel", "mediterrâneo", 0,
  [("Aeroporto Humberto Delgado", "LIS", "Lisboa", "dentro da cidade, ao norte", 38.7742, -9.1342)],
  ["Baixa|38.7105|-9.1375|predio4-6", "Alfama|38.7120|-9.1300|sobrado", "Bairro Alto|38.7130|-9.1450|sobrado", "Alvalade|38.7530|-9.1440|predio4-9", "Areeiro|38.7420|-9.1330|predio5-9", "Belém|38.6970|-9.2060|sobrado", "Alcântara|38.7060|-9.1740|misto", "Marvila|38.7400|-9.1040|galpao", "Campo de Ourique|38.7170|-9.1660|predio4-7", "Olivais|38.7680|-9.1150|predio5-12"],
  [("Arco da Praça do Rio", "tourist_attraction", 38.7084, -9.1368, "arco"), ("Castelo da Colina", "tourist_attraction", 38.7139, -9.1335, "castelo"), ("Torre à Beira do Tejo", "tourist_attraction", 38.6930, -9.2140, "castelo"), ("Mosteiro de Belém", "church", 38.6979, -9.2067, "igreja")],
  ["Avenida Almirante Reis", "Avenida da Liberdade", "Avenida Infante Dom Henrique", "Avenida da República", "Rua Augusta", "Avenida de Roma", "Avenida 24 de Julho"])
C("porto", "Porto", "", "Portugal", (41.1496, -8.6110), "pt-pt", "pastel", "mediterrâneo", 0,
  [("Aeroporto Francisco Sá Carneiro", "OPO", "Maia", "ao norte, em outro município", 41.2421, -8.6786)],
  ["Baixa|41.1496|-8.6110|predio4-6", "Ribeira|41.1410|-8.6130|sobrado", "Cedofeita|41.1560|-8.6220|sobrado", "Boavista|41.1590|-8.6400|predio5-12", "Foz do Douro|41.1520|-8.6740|casa", "Matosinhos|41.1820|-8.6890|predio4-9", "Vila Nova de Gaia|41.1290|-8.6100|galpao", "Paranhos|41.1740|-8.6050|misto"],
  [("Torre dos Clérigos", "church", 41.1458, -8.6139, "igreja"), ("Casa da Música Branca", "museum", 41.1589, -8.6307, "museu"), ("Mercado do Bolhão", "supermarket", 41.1493, -8.6072, "mercado"), ("Palácio da Bolsa", "museum", 41.1414, -8.6157, "palacio")],
  ["Via Norte", "Avenida da Boavista", "Avenida dos Aliados", "Rua de Santa Catarina", "Avenida de Brasil", "Rua do Campo Alegre"])
C("madri", "Madri", "", "Espanha", (40.4168, -3.7038), "es-es", "mediterraneo", "mediterrâneo", 1,
  [("Aeropuerto de Barajas", "MAD", "Madri", "a nordeste", 40.4840, -3.5680)],
  ["Sol|40.4168|-3.7038|predio4-7", "Malasaña|40.4260|-3.7040|predio4-6", "La Latina|40.4110|-3.7110|predio3-5", "Salamanca|40.4290|-3.6800|predio6-8", "Chamberí|40.4350|-3.7030|predio6-8", "Retiro|40.4080|-3.6760|predio6-9", "Chamartín|40.4590|-3.6770|torre8-25", "Hortaleza|40.4720|-3.6400|misto", "Barajas|40.4730|-3.5800|casa"],
  [("Palácio Real", "tourist_attraction", 40.4180, -3.7143, "palacio"), ("Porta de Pedra", "tourist_attraction", 40.4200, -3.6887, "arco"), ("Estádio do Norte", "stadium", 40.4531, -3.6883, "estadio"), ("Museu do Passeio", "museum", 40.4138, -3.6921, "museu")],
  ["Autovía del Nordeste", "Gran Vía", "Paseo de la Castellana", "Calle de Alcalá", "Paseo del Prado", "Calle Mayor"])
C("barcelona", "Barcelona", "", "Espanha", (41.3870, 2.1701), "es-es", "mediterraneo", "mediterrâneo", 1,
  [("Aeropuerto de El Prat", "BCN", "El Prat de Llobregat", "a sudoeste, junto ao mar", 41.2974, 2.0833)],
  ["Barri Gòtic|41.3830|2.1770|predio4-6", "Eixample|41.3920|2.1620|predio6-8", "Gràcia|41.4030|2.1570|predio3-5", "La Barceloneta|41.3800|2.1890|predio4-6", "Poblenou|41.4000|2.2000|galpao", "Sants|41.3750|2.1370|predio4-7", "Les Corts|41.3850|2.1300|torre7-14", "L'Hospitalet de Llobregat|41.3600|2.1000|predio5-10", "El Prat de Llobregat|41.3250|2.0950|misto"],
  [("Basílica das Torres", "church", 41.4036, 2.1744, "igreja"), ("Castelo do Monte", "tourist_attraction", 41.3634, 2.1660, "castelo"), ("Estádio do Oeste", "stadium", 41.3809, 2.1228, "estadio"), ("Torre Colorida", "tourist_attraction", 41.4036, 2.1894, "vidro")],
  ["Gran Via", "Avinguda Diagonal", "Passeig de Gràcia", "La Rambla", "Ronda Litoral", "Avinguda del Paral·lel"], retangular=45)
C("paris", "Paris", "", "França", (48.8534, 2.3488), "fr", "haussmann", "temperado", 1,
  [("Aéroport d'Orly", "ORY", "Orly", "ao sul, fora da cidade", 48.7262, 2.3652), ("Aéroport Charles de Gaulle", "CDG", "Roissy", "a nordeste, fora da cidade", 49.0097, 2.5500)],
  ["Le Marais|48.8590|2.3620|predio5-7", "Quartier Latin|48.8480|2.3460|predio5-7", "Montmartre|48.8860|2.3400|predio4-6", "Champs-Élysées|48.8690|2.3080|predio6-7", "Saint-Germain-des-Prés|48.8540|2.3330|predio5-7", "Bastille|48.8530|2.3700|predio5-7", "Montparnasse|48.8420|2.3210|predio6-12", "Belleville|48.8720|2.3850|predio4-8", "Villejuif|48.7920|2.3640|misto", "Ivry-sur-Seine|48.8130|2.3850|predio5-12"],
  [("Torre de Ferro", "tourist_attraction", 48.8584, 2.2945, "ferro"), ("Arco do Triunfo", "tourist_attraction", 48.8738, 2.2950, "arco"), ("Catedral da Ilha", "church", 48.8530, 2.3499, "igreja"), ("Museu do Palácio Real", "museum", 48.8606, 2.3376, "palacio"), ("Basílica da Colina", "church", 48.8867, 2.3431, "igreja")],
  ["Autoroute du Soleil", "Avenue des Champs-Élysées", "Boulevard Saint-Germain", "Rue de Rivoli", "Boulevard Haussmann", "Avenue d'Italie", "Quai de la Seine"])
C("londres", "Londres", "", "Reino Unido", (51.5074, -0.1278), "en-gb", "tijolo", "temperado chuvoso", 0,
  [("London City Airport", "LCY", "Londres", "nas docas, a leste", 51.5048, 0.0495), ("Heathrow Airport", "LHR", "Hillingdon", "a oeste, longe do centro", 51.4700, -0.4543)],
  ["Westminster|51.4995|-0.1300|predio4-7", "Soho|51.5130|-0.1340|predio3-6", "City of London|51.5145|-0.0900|torre10-35", "Camden Town|51.5390|-0.1426|sobrado", "South Bank|51.5050|-0.1130|predio5-14", "Shoreditch|51.5260|-0.0790|galpao", "Canary Wharf|51.5050|-0.0200|torre20-45", "Notting Hill|51.5150|-0.2050|sobrado", "Greenwich|51.4800|-0.0050|sobrado", "Stratford|51.5420|-0.0030|misto"],
  [("Torre do Relógio", "tourist_attraction", 51.5007, -0.1246, "obelisco"), ("Fortaleza do Rio", "tourist_attraction", 51.5081, -0.0759, "castelo"), ("Catedral da Cúpula", "church", 51.5138, -0.0984, "igreja"), ("Estilhaço de Vidro", "tourist_attraction", 51.5045, -0.0865, "agulha"), ("Usina das Chaminés", "museum", 51.4818, -0.1446, "chamines")],
  ["Commercial Road", "The Strand", "Whitehall", "Oxford Street", "Piccadilly", "Victoria Embankment", "Euston Road"], mao="esquerda")
C("roma", "Roma", "", "Itália", (41.8933, 12.4829), "it", "mediterraneo", "mediterrâneo", 1,
  [("Aeroporto di Ciampino", "CIA", "Ciampino", "a sudeste, fora da cidade", 41.7994, 12.5949), ("Aeroporto di Fiumicino", "FCO", "Fiumicino", "a sudoeste, junto ao mar", 41.8003, 12.2389)],
  ["Centro Storico|41.8980|12.4750|predio4-5", "Trastevere|41.8880|12.4690|sobrado", "Monti|41.8950|12.4920|predio4-6", "Prati|41.9080|12.4620|predio5-7", "Testaccio|41.8780|12.4760|predio4-6", "San Giovanni|41.8840|12.5130|predio5-8", "Esquilino|41.8950|12.5050|predio5-7", "Tuscolano|41.8650|12.5400|predio6-9", "Cinecittà|41.8480|12.5770|misto"],
  [("Anfiteatro Antigo", "tourist_attraction", 41.8902, 12.4922, "coliseu"), ("Basílica da Cúpula", "church", 41.9022, 12.4539, "igreja"), ("Castelo do Rio", "tourist_attraction", 41.9031, 12.4663, "forte"), ("Altar de Mármore", "tourist_attraction", 41.8946, 12.4831, "palacio")],
  ["Via Appia Nuova", "Via del Corso", "Via dei Fori Imperiali", "Via Nazionale", "Lungotevere", "Via Cola di Rienzo"])
C("amsterda", "Amsterdã", "", "Países Baixos", (52.3731, 4.8926), "nl", "tijolo", "temperado chuvoso", 1,
  [("Luchthaven Schiphol", "AMS", "Haarlemmermeer", "a sudoeste, fora da cidade", 52.3105, 4.7683)],
  ["Centrum|52.3731|4.8926|predio4-5", "Jordaan|52.3740|4.8800|predio3-5", "De Pijp|52.3550|4.8950|predio4-5", "Oud-West|52.3660|4.8710|predio4-5", "Oost|52.3600|4.9300|predio4-6", "Noord|52.3950|4.9200|casa", "Zuidas|52.3380|4.8720|torre12-25", "Slotervaart|52.3570|4.8350|predio4-8", "Badhoevedorp|52.3370|4.7800|casa"],
  [("Palácio da Praça", "tourist_attraction", 52.3732, 4.8914, "palacio"), ("Museu dos Mestres", "museum", 52.3600, 4.8852, "castelo"), ("Igreja do Oeste", "church", 52.3745, 4.8840, "igreja"), ("Torre do Norte", "tourist_attraction", 52.3840, 4.9020, "vidro")],
  ["Haagseweg", "Damrak", "Ceintuurbaan", "Overtoom", "Prins Hendrikkade", "Wibautstraat"])
C("berlim", "Berlim", "", "Alemanha", (52.5200, 13.4050), "de", "metropole", "temperado", 1,
  [("Flughafen Berlin Brandenburg", "BER", "Schönefeld", "a sudeste, fora da cidade", 52.3667, 13.5033)],
  ["Mitte|52.5200|13.4050|predio5-8", "Prenzlauer Berg|52.5390|13.4240|predio5-6", "Kreuzberg|52.4970|13.4030|predio5-6", "Friedrichshain|52.5150|13.4540|predio5-7", "Charlottenburg|52.5160|13.3040|predio5-6", "Neukölln|52.4770|13.4400|predio5-6", "Schöneberg|52.4830|13.3550|predio5-6", "Treptow|52.4900|13.4700|galpao", "Adlershof|52.4350|13.5450|misto"],
  [("Portão da Praça", "tourist_attraction", 52.5163, 13.3777, "arco"), ("Torre de Televisão", "tourist_attraction", 52.5208, 13.4094, "torre"), ("Parlamento da Cúpula", "tourist_attraction", 52.5186, 13.3762, "palacio"), ("Catedral do Rio", "church", 52.5191, 13.4010, "igreja")],
  ["Adlergestell", "Unter den Linden", "Karl-Marx-Allee", "Friedrichstraße", "Kurfürstendamm", "Potsdamer Straße"])
# ---------------------------------------------------------------- Ásia, África e Oceania
C("toquio", "Tóquio", "", "Japão", (35.6812, 139.7671), "ja", "toquio", "temperado", 9,
  [("Aeroporto de Haneda", "HND", "Tóquio", "Ota, junto à baía", 35.5494, 139.7798), ("Aeroporto de Narita", "NRT", "Narita", "em Chiba, bem distante", 35.7720, 140.3929)],
  ["Marunouchi|35.6812|139.7640|torre12-35", "Ginza|35.6717|139.7650|predio7-12", "Akihabara|35.6984|139.7731|predio6-10", "Asakusa|35.7119|139.7967|sobrado", "Shinjuku|35.6938|139.7034|torre15-45", "Shibuya|35.6595|139.7005|torre8-30", "Roppongi|35.6628|139.7315|torre8-35", "Shinagawa|35.6285|139.7388|torre10-28", "Ueno|35.7090|139.7740|predio5-9", "Kamata|35.5620|139.7160|sobrado", "Koto|35.6720|139.8170|misto"],
  [("Torre Vermelha", "tourist_attraction", 35.6586, 139.7454, "ferro"), ("Torre do Céu", "tourist_attraction", 35.7101, 139.8107, "torre"), ("Palácio do Fosso", "tourist_attraction", 35.6852, 139.7528, "castelo"), ("Templo do Portão Grande", "tourist_attraction", 35.7148, 139.7967, "museu"), ("Prefeitura das Torres", "tourist_attraction", 35.6896, 139.6917, "gemeas")],
  ["Shuto Bayshore", "Chuo-dori", "Yasukuni-dori", "Meiji-dori", "Aoyama-dori", "Sotobori-dori", "Harumi-dori"], mao="esquerda")
C("dubai", "Dubai", "", "Emirados Árabes Unidos", (25.2300, 55.2900), "ar", "deserto", "desértico", 4,
  [("Aeroporto Internacional de Dubai", "DXB", "Dubai", "a leste do canal, dentro da cidade", 25.2532, 55.3657)],
  ["Bur Dubai|25.2550|55.2950|predio4-10", "Deira|25.2690|55.3090|predio5-12", "Downtown Dubai|25.1950|55.2760|torre30-50", "Karama|25.2480|55.3030|predio4-8", "Jumeirah|25.2050|55.2400|casa", "Satwa|25.2220|55.2750|misto", "Business Bay|25.1850|55.2650|torre25-45", "Garhoud|25.2430|55.3500|casa"],
  [("Agulha do Deserto", "tourist_attraction", 25.1972, 55.2744, "agulha"), ("Hotel da Vela", "tourist_attraction", 25.2085, 55.2440, "vidro"), ("Museu do Futuro Claro", "museum", 25.2192, 55.2820, "coliseu"), ("Forte Antigo", "museum", 25.2635, 55.2972, "forte")],
  ["Airport Road", "Sheikh Zayed Road", "Jumeirah Road", "Al Maktoum Road", "Khalid Bin Al Waleed Road", "Al Wasl Road"])
C("cairo", "Cairo", "", "Egito", (30.0444, 31.2357), "ar", "deserto", "desértico", 2,
  [("Aeroporto Internacional do Cairo", "CAI", "Cairo", "a nordeste, em Heliópolis", 30.1127, 31.4000)],
  ["Downtown|30.0480|31.2400|predio5-9", "Zamalek|30.0610|31.2200|predio6-14", "Garden City|30.0360|31.2310|predio5-10", "Khan el-Khalili|30.0477|31.2623|sobrado", "Dokki|30.0380|31.2120|predio7-14", "Heliopolis|30.0910|31.3220|predio5-9", "Nasr City|30.0560|31.3400|predio6-12", "Abbassia|30.0720|31.2830|misto", "Giza|30.0130|31.2089|predio6-12", "Nazlet El-Semman|29.9780|31.1470|casa"],
  [("Pirâmide do Planalto", "tourist_attraction", 29.9792, 31.1342, "piramide"), ("Torre do Lótus", "tourist_attraction", 30.0459, 31.2243, "torre"), ("Cidadela", "tourist_attraction", 30.0287, 31.2599, "castelo"), ("Museu das Antiguidades", "museum", 30.0478, 31.2336, "palacio")],
  ["Salah Salem", "Corniche do Nilo", "Avenida Ramsés", "Rua Talaat Harb", "Avenida 26 de Julho", "Avenida Al Orouba"], moeda=("E£", 9), precos=0.7)
C("cidade-do-cabo", "Cidade do Cabo", "", "África do Sul", (-33.9249, 18.4241), "en-au", "pastel", "mediterrâneo", 2,
  [("Cape Town Airport", "CPT", "Cidade do Cabo", "a leste, fora do centro", -33.9694, 18.5970)],
  ["City Bowl|-33.9249|18.4241|torre8-22", "Bo-Kaap|-33.9200|18.4150|sobrado", "Sea Point|-33.9170|18.3870|predio5-12", "Woodstock|-33.9270|18.4460|galpao", "Observatory|-33.9380|18.4700|sobrado", "Claremont|-33.9810|18.4650|misto", "Pinelands|-33.9330|18.5080|casa", "Athlone|-33.9650|18.5040|casa", "Langa|-33.9450|18.5310|casa"],
  [("Castelo da Baía", "tourist_attraction", -33.9259, 18.4276, "castelo"), ("Estádio do Mar", "stadium", -33.9035, 18.4113, "estadio"), ("Prefeitura do Relógio", "tourist_attraction", -33.9253, 18.4240, "palacio")],
  ["Settlers Way", "Long Street", "Beach Road", "Victoria Road", "Adderley Street", "Nelson Mandela Boulevard"], moeda=("R", 3.2), mao="esquerda")
C("sydney", "Sydney", "NSW", "Austrália", (-33.8688, 151.2093), "en-au", "vitoriano", "subtropical", 10,
  [("Sydney Airport", "SYD", "Sydney", "ao sul, junto à baía de Botany", -33.9461, 151.1772)],
  ["Sydney CBD|-33.8688|151.2093|torre18-45", "The Rocks|-33.8590|151.2080|sobrado", "Surry Hills|-33.8850|151.2120|sobrado", "Paddington|-33.8840|151.2300|sobrado", "Bondi|-33.8910|151.2650|predio3-5", "Newtown|-33.8980|151.1790|sobrado", "North Sydney|-33.8390|151.2070|torre10-28", "Alexandria|-33.9080|151.1950|galpao", "Mascot|-33.9270|151.1930|misto"],
  [("Casa das Velas", "tourist_attraction", -33.8568, 151.2153, "velas"), ("Torre do Centro", "tourist_attraction", -33.8704, 151.2088, "torre"), ("Catedral do Parque", "church", -33.8713, 151.2133, "igreja"), ("Estádio do Leste", "stadium", -33.8893, 151.2250, "estadio")],
  ["Southern Cross Drive", "George Street", "Oxford Street", "Harbour Bridge Road", "Parramatta Road", "Bondi Road"], mao="esquerda")
