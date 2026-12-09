#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
    #define CLEAR_CMD "cls"
#else
    #define CLEAR_CMD "clear"
#endif

#define PRODUCTS_FILE   "productos.txt"
#define HISTORY_FILE    "historial.bin"
#define MAX_PRODUCTS    200
#define MAX_ORDER_ITEMS 100
#define IVA_RATE        0.21
#ifdef _WIN32
    #include <windows.h>
#endif

#define ANSI_CYAN        "\x1b[36m"
#define ANSI_BRIGHT_CYAN "\x1b[96m"
#define ANSI_RESET       "\x1b[0m"
#ifdef _WIN32
void applyConsoleCyan(void) {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        /* 11 = Light Cyan (celeste/cyan brillante) | 3 = Cyan oscuro */
        SetConsoleTextAttribute(hOut, 11);
    }
}
#else
void applyConsoleCyan(void) {
    printf("\x1b[96m");
    fflush(stdout);
}
#endif
typedef struct {
    char id[16];
    char type[24];
    char spec[64];
    char name[64];
    int qty;
    double price;
} Product;

typedef struct {
    char id[16];
    char type[24];
    char spec[64];
    char name[64];
    int qty;
    double unit_price;
    double line_total;
} OrderLine;

typedef struct {
    char invoice_id[32];
    char datetime[32];
    char customer[64];
    char dni[24];
    char email[64];
    char payment_method[48];
    char transfer_ref[48];
    char status[24];
    char cashier_id[24];
    int item_count;
    OrderLine items[MAX_ORDER_ITEMS];
    double subtotal;
    double iva;
    double total_paid;
} PurchaseRecord;

/* ----------------- Consola y lectura limpia ----------------- */

void clearScreen(void) {
    system(CLEAR_CMD);
    applyConsoleCyan();
}

void pauseScreen(void) {
    char tmp[16];
    printf("\nENTER para volver...");
    fflush(stdout);
    fgets(tmp, sizeof(tmp), stdin);
}

void trimNewline(char *str) {
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r')) {
        str[len - 1] = '\0';
        len--;
    }
}

void toLowerCopy(const char *src, char *dst, size_t size) {
    size_t i = 0;
    for (; i + 1 < size && src[i] != '\0'; i++) {
        dst[i] = (char)tolower((unsigned char)src[i]);
    }
    dst[i] = '\0';
}

/* Lee un campo redibujando la cabecera y el paso actual si hay error */
void promptTextRedraw(
    void (*redraw_header)(const void *ctx),
    const void *ctx,
    const char *step_label,
    const char *label,
    const char *hint,
    char *buffer,
    size_t size,
    int allow_spaces
) {
    char notice[160] = "";
    while (1) {
        clearScreen();
        if (redraw_header) {
            redraw_header(ctx);
        }
        if (step_label && step_label[0] != '\0') {
            printf("[%s]\n", step_label);
        }
        if (notice[0] != '\0') {
            printf(">> %s\n", notice);
        }
        printf("%s (%s): ", label, hint);
        fflush(stdout);

        if (!fgets(buffer, (int)size, stdin)) {
            buffer[0] = '\0';
            return;
        }
        trimNewline(buffer);

        if (buffer[0] == '\0') {
            snprintf(notice, sizeof(notice), "No puede quedar vacio.");
            continue;
        }
        if (!allow_spaces && strchr(buffer, ' ') != NULL) {
            snprintf(notice, sizeof(notice), "No debe contener espacios.");
            continue;
        }
        return;
    }
}

int promptIntRedraw(
    void (*redraw_header)(const void *ctx),
    const void *ctx,
    const char *step_label,
    const char *label,
    const char *hint,
    int min_val,
    int max_val
) {
    char notice[160] = "";
    char line[64];
    char *endptr;
    long val;

    while (1) {
        clearScreen();
        if (redraw_header) {
            redraw_header(ctx);
        }
        if (step_label && step_label[0] != '\0') {
            printf("[%s]\n", step_label);
        }
        if (notice[0] != '\0') {
            printf(">> %s\n", notice);
        }
        printf("%s (%s): ", label, hint);
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) {
            return min_val;
        }
        trimNewline(line);
        if (line[0] == '\0') {
            snprintf(notice, sizeof(notice), "Ingrese un numero entre %d y %d.", min_val, max_val);
            continue;
        }
        val = strtol(line, &endptr, 10);
        if (*endptr != '\0' || val < min_val || val > max_val) {
            snprintf(notice, sizeof(notice), "Valor invalido. Debe estar entre %d y %d.", min_val, max_val);
            continue;
        }
        return (int)val;
    }
}

double promptDoubleRedraw(
    void (*redraw_header)(const void *ctx),
    const void *ctx,
    const char *step_label,
    const char *label,
    const char *hint,
    double min_val
) {
    char notice[160] = "";
    char line[64];
    char *endptr;
    double val;

    while (1) {
        clearScreen();
        if (redraw_header) {
            redraw_header(ctx);
        }
        if (step_label && step_label[0] != '\0') {
            printf("[%s]\n", step_label);
        }
        if (notice[0] != '\0') {
            printf(">> %s\n", notice);
        }
        printf("%s (%s): ", label, hint);
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) {
            return min_val;
        }
        trimNewline(line);
        for (size_t i = 0; line[i] != '\0'; i++) {
            if (line[i] == ',') line[i] = '.';
        }
        if (line[0] == '\0') {
            snprintf(notice, sizeof(notice), "Ingrese un monto mayor o igual a %.2f.", min_val);
            continue;
        }
        val = strtod(line, &endptr);
        if (*endptr != '\0' || val < min_val) {
            snprintf(notice, sizeof(notice), "Monto invalido. Minimo: %.2f.", min_val);
            continue;
        }
        return val;
    }
}

/* Acepta y / Y / n / N sin importar mayusculas ni minusculas */
char promptYesNoRedraw(
    void (*redraw_header)(const void *ctx),
    const void *ctx,
    const char *step_label,
    const char *question
) {
    char notice[160] = "";
    char line[32];

    while (1) {
        clearScreen();
        if (redraw_header) {
            redraw_header(ctx);
        }
        if (step_label && step_label[0] != '\0') {
            printf("[%s]\n", step_label);
        }
        if (notice[0] != '\0') {
            printf(">> %s\n", notice);
        }
        printf("%s [Y/N]: ", question);
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) {
            return 'N';
        }
        trimNewline(line);
        if (strlen(line) == 1) {
            char c = (char)toupper((unsigned char)line[0]);
            if (c == 'Y' || c == 'N') {
                return c;
            }
        }
        snprintf(notice, sizeof(notice), "Escriba Y o N (mayuscula o minuscula).");
    }
}

/* ----------------- Persistencia de productos (.txt) ----------------- */

void loadDefaultProducts(Product *products, int *count) {
    Product defaults[] = {
        {"0001", "Laptop", "Intel Core i5(10th Gen)", "Dell Inspiron 15 5590", 23, 1166.0},
        {"0002", "Laptop", "Intel Core i3(10th Gen)", "Asus X412FA-EK361T",    14,  701.0},
        {"0003", "Laptop", "Intel Core i5(8th Gen)",  "Lenovo Ideapad 330",     8,  771.0},
        {"0004", "Laptop", "Intel Core i5 (8th Gen)", "Huawei Mach-W19B",      19, 1368.0},
        {"0006", "Laptop", "Intel Core i5(10th Gen)", "HP 15s-du1034tu",       31,  947.0}
    };
    int n = (int)(sizeof(defaults) / sizeof(defaults[0]));
    for (int i = 0; i < n; i++) {
        products[i] = defaults[i];
    }
    *count = n;
}

int saveProductsToTxt(const Product *products, int count) {
    FILE *fp = fopen(PRODUCTS_FILE, "w");
    if (!fp) return 0;
    fprintf(fp, "%d\n", count);
    for (int i = 0; i < count; i++) {
        fprintf(fp, "%s|%s|%s|%s|%d|%.2f\n",
                products[i].id,
                products[i].type,
                products[i].spec,
                products[i].name,
                products[i].qty,
                products[i].price);
    }
    fclose(fp);
    return 1;
}

void loadProductsFromTxt(Product *products, int *count) {
    FILE *fp = fopen(PRODUCTS_FILE, "r");
    if (!fp) {
        loadDefaultProducts(products, count);
        saveProductsToTxt(products, *count);
        return;
    }

    char line[512];
    int total = 0;
    if (!fgets(line, sizeof(line), fp) || sscanf(line, "%d", &total) != 1 || total < 0 || total > MAX_PRODUCTS) {
        fclose(fp);
        loadDefaultProducts(products, count);
        saveProductsToTxt(products, *count);
        return;
    }

    int loaded = 0;
    while (loaded < total && fgets(line, sizeof(line), fp)) {
        trimNewline(line);
        if (line[0] == '\0') continue;

        char *p1 = strchr(line, '|'); if (!p1) continue; *p1 = '\0';
        char *p2 = strchr(p1 + 1, '|'); if (!p2) continue; *p2 = '\0';
        char *p3 = strchr(p2 + 1, '|'); if (!p3) continue; *p3 = '\0';
        char *p4 = strchr(p3 + 1, '|'); if (!p4) continue; *p4 = '\0';
        char *p5 = strchr(p4 + 1, '|'); if (!p5) continue; *p5 = '\0';

        Product item;
        memset(&item, 0, sizeof(item));
        snprintf(item.id, sizeof(item.id), "%s", line);
        snprintf(item.type, sizeof(item.type), "%s", p1 + 1);
        snprintf(item.spec, sizeof(item.spec), "%s", p2 + 1);
        snprintf(item.name, sizeof(item.name), "%s", p3 + 1);
        item.qty = atoi(p4 + 1);
        item.price = atof(p5 + 1);

        products[loaded++] = item;
    }

    fclose(fp);
    *count = loaded;
}

int findProductIndexById(const Product *products, int count, const char *id) {
    for (int i = 0; i < count; i++) {
        if (strcmp(products[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

/* ----------------- Impresion de tablas ----------------- */

void printCatalogTable(const Product *products, int count) {
    printf("*************************************************************************************************************\n");
    printf("ID       TYPE            SPECIFICATION                   NAME                   QTY          PRICE ($)\n");
    printf("*************************************************************************************************************\n");
    for (int i = 0; i < count; i++) {
        char qty_bracket[16];
        snprintf(qty_bracket, sizeof(qty_bracket), "[%02d]", products[i].qty);
        printf("%-8s %-8s %-32s %-24s %-12s %.0f\n",
               products[i].id,
               products[i].type,
               products[i].spec,
               products[i].name,
               qty_bracket,
               products[i].price);
        if (i < count - 1) {
            printf("+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+\n");
        }
    }
    printf("*************************************************************************************************************\n");
}

void printOrderTable(const OrderLine *lines, int count) {
    printf("*************************************************************************************************************\n");
    printf("ID       TYPE            SPECIFICATION                   NAME                   QTY          PRICE ($)\n");
    printf("*************************************************************************************************************\n");
    for (int i = 0; i < count; i++) {
        char qty_bracket[16];
        snprintf(qty_bracket, sizeof(qty_bracket), "[%02d]", lines[i].qty);
        printf("%-8s %-8s %-32s %-24s %-12s %.0f\n",
               lines[i].id,
               lines[i].type,
               lines[i].spec,
               lines[i].name,
               qty_bracket,
               lines[i].line_total);
        if (i < count - 1) {
            printf("+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+\n");
        }
    }
    printf("*************************************************************************************************************\n");
}

void printPurchaseRecord(const PurchaseRecord *rec) {
    char payment_display[100];
    if (rec->transfer_ref[0] != '\0' && strcmp(rec->transfer_ref, "N/A") != 0) {
        snprintf(payment_display, sizeof(payment_display), "%s (Ref #%s)", rec->payment_method, rec->transfer_ref);
    } else {
        snprintf(payment_display, sizeof(payment_display), "%s", rec->payment_method);
    }

    printf("=============================================================================================================\n");
    printf("INVOICE ID : %-28s DATE / TIME  : %s\n", rec->invoice_id, rec->datetime);
    printf("CUSTOMER   : %-28s TAX ID (DNI) : %s\n", rec->customer, rec->dni);
    printf("EMAIL      : %-28s PAYMENT      : %s\n", rec->email, payment_display);
    printf("STATUS     : %-28s CASHIER ID   : %s\n", rec->status, rec->cashier_id);
    printf("=============================================================================================================\n");
    printf("ID       TYPE            SPECIFICATION                   NAME                   QTY          TOTAL ($)\n");
    printf("*************************************************************************************************************\n");
    for (int i = 0; i < rec->item_count; i++) {
        char qty_bracket[16];
        snprintf(qty_bracket, sizeof(qty_bracket), "[%02d]", rec->items[i].qty);
        printf("%-8s %-8s %-32s %-24s %-12s %.2f\n",
               rec->items[i].id,
               rec->items[i].type,
               rec->items[i].spec,
               rec->items[i].name,
               qty_bracket,
               rec->items[i].line_total);
        if (i < rec->item_count - 1) {
            printf("+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+--------+\n");
        }
    }
    printf("*************************************************************************************************************\n");
    printf("                                                                        SUBTOTAL      :     $%.2f\n", rec->subtotal);
    printf("                                                                        IVA (21%%)     :      $%.2f\n", rec->iva);
    printf("                                                                        -----------------------------\n");
    printf("                                                                        TOTAL PAID    :     $%.2f\n\n", rec->total_paid);
}

/* ----------------- Persistencia de historial (.bin) ----------------- */

void seedDefaultHistoryIfEmpty(void) {
    FILE *check = fopen(HISTORY_FILE, "rb");
    if (check) {
        fseek(check, 0, SEEK_END);
        long sz = ftell(check);
        fclose(check);
        if (sz > 0) return;
    }

    FILE *fp = fopen(HISTORY_FILE, "wb");
    if (!fp) return;

    PurchaseRecord r1;
    memset(&r1, 0, sizeof(r1));
    snprintf(r1.invoice_id, sizeof(r1.invoice_id), "#ORD-2026-0841");
    snprintf(r1.datetime, sizeof(r1.datetime), "09/12/2026 - 02:18:44");
    snprintf(r1.customer, sizeof(r1.customer), "Lucas M. Fernandez");
    snprintf(r1.dni, sizeof(r1.dni), "38.492.110");
    snprintf(r1.email, sizeof(r1.email), "lfernandez@mail.com");
    snprintf(r1.payment_method, sizeof(r1.payment_method), "Credit Card (Visa **** 4821)");
    snprintf(r1.transfer_ref, sizeof(r1.transfer_ref), "N/A");
    snprintf(r1.status, sizeof(r1.status), "COMPLETED");
    snprintf(r1.cashier_id, sizeof(r1.cashier_id), "TERM-02");
    r1.item_count = 3;
    r1.items[0] = (OrderLine){"0001", "Laptop", "Intel Core i5(10th Gen)", "Dell Inspiron 15 5590", 1, 1166.0, 1166.0};
    r1.items[1] = (OrderLine){"0002", "Laptop", "Intel Core i3(10th Gen)", "Asus X412FA-EK361T",    2,  701.0, 1402.0};
    r1.items[2] = (OrderLine){"0004", "Laptop", "Intel Core i5 (8th Gen)", "Huawei Mach-W19B",      1, 1368.0, 1368.0};
    r1.subtotal = 3936.00;
    r1.iva = r1.subtotal * IVA_RATE;
    r1.total_paid = r1.subtotal + r1.iva;

    PurchaseRecord r2;
    memset(&r2, 0, sizeof(r2));
    snprintf(r2.invoice_id, sizeof(r2.invoice_id), "#ORD-2026-0840");
    snprintf(r2.datetime, sizeof(r2.datetime), "08/12/2026 - 19:42:10");
    snprintf(r2.customer, sizeof(r2.customer), "Sofia R. Castellanos");
    snprintf(r2.dni, sizeof(r2.dni), "41.209.874");
    snprintf(r2.email, sizeof(r2.email), "scastellanos@mail.com");
    snprintf(r2.payment_method, sizeof(r2.payment_method), "Bank Transfer");
    snprintf(r2.transfer_ref, sizeof(r2.transfer_ref), "994102");
    snprintf(r2.status, sizeof(r2.status), "COMPLETED");
    snprintf(r2.cashier_id, sizeof(r2.cashier_id), "TERM-01");
    r2.item_count = 2;
    r2.items[0] = (OrderLine){"0003", "Laptop", "Intel Core i5(8th Gen)",  "Lenovo Ideapad 330", 1, 771.0, 771.0};
    r2.items[1] = (OrderLine){"0006", "Laptop", "Intel Core i5(10th Gen)", "HP 15s-du1034tu",    1, 947.0, 947.0};
    r2.subtotal = 1718.00;
    r2.iva = r2.subtotal * IVA_RATE;
    r2.total_paid = r2.subtotal + r2.iva;

    fwrite(&r1, sizeof(PurchaseRecord), 1, fp);
    fwrite(&r2, sizeof(PurchaseRecord), 1, fp);
    fclose(fp);
}

int appendPurchaseToBinary(const PurchaseRecord *rec) {
    FILE *fp = fopen(HISTORY_FILE, "ab");
    if (!fp) return 0;
    size_t written = fwrite(rec, sizeof(PurchaseRecord), 1, fp);
    fclose(fp);
    return written == 1;
}

/* ----------------- Cabeceras auxiliares para redibujo limpio ----------------- */

typedef struct {
    const Product *products;
    int count;
    const Product *draft;
} AddProdCtx;

void headerAddProduct(const void *raw) {
    const AddProdCtx *c = (const AddProdCtx *)raw;
    printf("-------------------\n");
    printf("Add New Product\n");
    printf("-------------------\n\n");
    if (c->draft && (c->draft->id[0] || c->draft->type[0] || c->draft->spec[0] || c->draft->name[0])) {
        printf("Cargado -> ID: %-6s | TYPE: %-10s | SPEC: %-24s | NAME: %s\n\n",
               c->draft->id[0] ? c->draft->id : "-",
               c->draft->type[0] ? c->draft->type : "-",
               c->draft->spec[0] ? c->draft->spec : "-",
               c->draft->name[0] ? c->draft->name : "-");
    }
}

typedef struct {
    const Product *products;
    int count;
} CatalogCtx;

void headerCatalog(const void *raw) {
    const CatalogCtx *c = (const CatalogCtx *)raw;
    printf("-------------------\n");
    printf("Add Order Details\n");
    printf("-------------------\n\n");
    printCatalogTable(c->products, c->count);
    printf("\n");
}

typedef struct {
    const OrderLine *lines;
    int count;
} OrderCtx;

void headerOrderTable(const void *raw) {
    const OrderCtx *c = (const OrderCtx *)raw;
    printf("-------------------\n");
    printf("Add Order Details\n");
    printf("-------------------\n\n");
    printOrderTable(c->lines, c->count);
    printf("\n");
}

void headerBuyerData(const void *raw) {
    (void)raw;
    printf("-------------------\n");
    printf("Buyer & Invoice Data\n");
    printf("-------------------\n");
    printf("Complete los datos del comprobante y cliente para guardar en historial.bin\n\n");
}

/* ----------------- Secciones del menu (switch) ----------------- */

void sectionViewProducts(const Product *products, int count) {
    clearScreen();
    printf("-------------------\n");
    printf("Catalog Products\n");
    printf("-------------------\n\n");
    if (count == 0) {
        printf("No hay productos cargados.\n");
    } else {
        printCatalogTable(products, count);
    }
    pauseScreen();
}

void sectionAddProduct(Product *products, int *count) {
    if (*count >= MAX_PRODUCTS) {
        clearScreen();
        printf("Limite maximo de productos alcanzado.\n");
        pauseScreen();
        return;
    }

    Product p;
    memset(&p, 0, sizeof(p));
    AddProdCtx ctx = {products, *count, &p};

    while (1) {
        promptTextRedraw(headerAddProduct, &ctx, "Paso 1/6 - ID",
                         "ID", "Case-sensitive, sin espacios, ej: 0007",
                         p.id, sizeof(p.id), 0);
        if (findProductIndexById(products, *count, p.id) != -1) {
            clearScreen();
            headerAddProduct(&ctx);
            printf("[Paso 1/6 - ID]\n>> Ya existe el ID '%s'. Presione ENTER y elija otro.\n", p.id);
            char tmp[16];
            fgets(tmp, sizeof(tmp), stdin);
        } else {
            break;
        }
    }

    promptTextRedraw(headerAddProduct, &ctx, "Paso 2/6 - Tipo de equipo",
                     "TYPE", "Case-sensitive, admite espacios, ej: Laptop / PC / TV / Monitor",
                     p.type, sizeof(p.type), 1);

    promptTextRedraw(headerAddProduct, &ctx, "Paso 3/6 - Especificacion",
                     "SPECIFICATION", "Case-sensitive, admite espacios, ej: Intel Core i5(10th Gen)",
                     p.spec, sizeof(p.spec), 1);

    promptTextRedraw(headerAddProduct, &ctx, "Paso 4/6 - Nombre del modelo",
                     "NAME", "Case-sensitive, admite espacios, ej: Dell Inspiron 15 5590",
                     p.name, sizeof(p.name), 1);

    p.qty = promptIntRedraw(headerAddProduct, &ctx, "Paso 5/6 - Stock inicial",
                            "QTY", "Entero de 0 a 9999, ej: 15", 0, 9999);

    p.price = promptDoubleRedraw(headerAddProduct, &ctx, "Paso 6/6 - Precio unitario",
                                 "PRICE ($)", "Numero mayor a 0 sin $, ej: 1200", 0.01);

    products[*count] = p;
    (*count)++;
    saveProductsToTxt(products, *count);

    clearScreen();
    headerAddProduct(&ctx);
    printf("[OK] Producto '%s' guardado en %s.\n", p.id, PRODUCTS_FILE);
    pauseScreen();
}

void sectionEditOrDeleteProduct(Product *products, int *count) {
    if (*count == 0) {
        clearScreen();
        printf("No hay productos cargados.\n");
        pauseScreen();
        return;
    }

    CatalogCtx cctx = {products, *count};
    char target_id[16];
    promptTextRedraw(headerCatalog, &cctx, "Buscar producto",
                     "ID del producto", "Case-sensitive, exacto como figura en ID, ej: 0002",
                     target_id, sizeof(target_id), 0);

    int idx = findProductIndexById(products, *count, target_id);
    if (idx == -1) {
        clearScreen();
        headerCatalog(&cctx);
        printf(">> No existe ningun producto con ID '%s'.\n", target_id);
        pauseScreen();
        return;
    }

    char item_hdr[160];
    snprintf(item_hdr, sizeof(item_hdr), "Seleccionado [%s] %s (%s) | QTY: [%02d] | PRICE: $%.0f",
             products[idx].id, products[idx].name, products[idx].type,
             products[idx].qty, products[idx].price);

    int action = promptIntRedraw(headerCatalog, &cctx, item_hdr,
                                 "Accion (1=Editar, 2=Eliminar, 0=Cancelar)",
                                 "0 a 2", 0, 2);

    switch (action) {
        case 1: {
            AddProdCtx ectx = {products, *count, &products[idx]};
            promptTextRedraw(headerAddProduct, &ectx, "Editar 1/5 - Tipo de equipo",
                             "TYPE", "Case-sensitive, ej: Laptop / PC / TV",
                             products[idx].type, sizeof(products[idx].type), 1);
            promptTextRedraw(headerAddProduct, &ectx, "Editar 2/5 - Especificacion",
                             "SPECIFICATION", "Case-sensitive, ej: Intel Core i5(10th Gen)",
                             products[idx].spec, sizeof(products[idx].spec), 1);
            promptTextRedraw(headerAddProduct, &ectx, "Editar 3/5 - Nombre",
                             "NAME", "Case-sensitive, ej: Dell Inspiron 15 5590",
                             products[idx].name, sizeof(products[idx].name), 1);
            products[idx].qty = promptIntRedraw(headerAddProduct, &ectx, "Editar 4/5 - Cantidad",
                                                "QTY", "Entero 0 a 9999", 0, 9999);
            products[idx].price = promptDoubleRedraw(headerAddProduct, &ectx, "Editar 5/5 - Precio",
                                                 "PRICE ($)", "Mayor a 0", 0.01);
            saveProductsToTxt(products, *count);

            clearScreen();
            printf("[OK] Producto '%s' actualizado.\n", products[idx].id);
            pauseScreen();
            break;
        }
        case 2: {
            char del = promptYesNoRedraw(headerCatalog, &cctx, "Confirmar eliminacion",
                                         "Eliminar este producto del catalogo?");
            if (del == 'Y') {
                for (int i = idx; i < *count - 1; i++) {
                    products[i] = products[i + 1];
                }
                (*count)--;
                saveProductsToTxt(products, *count);
                clearScreen();
                printf("[OK] Producto '%s' eliminado.\n", target_id);
            } else {
                clearScreen();
                printf("Eliminacion cancelada.\n");
            }
            pauseScreen();
            break;
        }
        case 0:
        default:
            break;
    }
}

void sectionCreatePurchaseOrder(Product *products, int *count) {
    if (*count == 0) {
        clearScreen();
        printf("No hay productos disponibles para comprar.\n");
        pauseScreen();
        return;
    }

    OrderLine order_lines[MAX_ORDER_ITEMS];
    int order_count = 0;
    CatalogCtx cctx = {products, *count};

    /* 1. Elegir productos y cantidades */
    while (order_count < MAX_ORDER_ITEMS) {
        char prod_id[16];
        char step_add[64];
        snprintf(step_add, sizeof(step_add), "Compra - Paso 1: Elegir productos (en carrito: %d)", order_count);

        promptTextRedraw(headerCatalog, &cctx, step_add,
                         "ID del producto", "Case-sensitive, ej: 0001 | o escriba FIN para continuar",
                         prod_id, sizeof(prod_id), 0);

        if (strcmp(prod_id, "FIN") == 0 || strcmp(prod_id, "fin") == 0) {
            break;
        }

        int idx = findProductIndexById(products, *count, prod_id);
        if (idx == -1) {
            clearScreen();
            headerCatalog(&cctx);
            printf(">> El ID '%s' no existe.\n", prod_id);
            pauseScreen();
            continue;
        }
        if (products[idx].qty <= 0) {
            clearScreen();
            headerCatalog(&cctx);
            printf(">> Sin stock para '%s'.\n", products[idx].id);
            pauseScreen();
            continue;
        }

        int max_q = products[idx].qty;
        char q_hint[64];
        snprintf(q_hint, sizeof(q_hint), "Stock disponible: %d (1 a %d)", max_q, max_q);
        int req_qty = promptIntRedraw(headerCatalog, &cctx, step_add,
                                    "Cantidad a llevar", q_hint, 1, max_q);

        int existing = -1;
        for (int i = 0; i < order_count; i++) {
            if (strcmp(order_lines[i].id, products[idx].id) == 0) {
                existing = i;
                break;
            }
        }

        if (existing != -1) {
            if (order_lines[existing].qty + req_qty > max_q) {
                clearScreen();
                headerCatalog(&cctx);
                printf(">> Supera el stock disponible (%d).\n", max_q);
                pauseScreen();
                continue;
            }
            order_lines[existing].qty += req_qty;
            order_lines[existing].line_total = order_lines[existing].qty * order_lines[existing].unit_price;
        } else {
            OrderLine line;
            memset(&line, 0, sizeof(line));
            snprintf(line.id, sizeof(line.id), "%s", products[idx].id);
            snprintf(line.type, sizeof(line.type), "%s", products[idx].type);
            snprintf(line.spec, sizeof(line.spec), "%s", products[idx].spec);
            snprintf(line.name, sizeof(line.name), "%s", products[idx].name);
            line.qty = req_qty;
            line.unit_price = products[idx].price;
            line.line_total = req_qty * products[idx].price;
            order_lines[order_count++] = line;
        }

        char more = promptYesNoRedraw(headerCatalog, &cctx, step_add,
                                      "Agregar otro producto al pedido?");
        if (more == 'N') {
            break;
        }
    }

    if (order_count == 0) {
        clearScreen();
        printf("Pedido vacio. No se realizo ninguna compra.\n");
        pauseScreen();
        return;
    }

    /* 2. Tabla Add Order Details y quitar items con Y/N */
    while (order_count > 0) {
        OrderCtx octx = {order_lines, order_count};
        char rem_id[16];
        promptTextRedraw(headerOrderTable, &octx, "Compra - Paso 2: Revisar / Quitar items",
                         "Enter Product ID to remove (or 0 to skip)",
                         "Case-sensitive, ej: 0003 | o 0 para seguir",
                         rem_id, sizeof(rem_id), 0);

        if (strcmp(rem_id, "0") == 0) {
            break;
        }

        int found = -1;
        for (int i = 0; i < order_count; i++) {
            if (strcmp(order_lines[i].id, rem_id) == 0) {
                found = i;
                break;
            }
        }

        if (found == -1) {
            clearScreen();
            headerOrderTable(&octx);
            printf(">> El ID '%s' no esta en el pedido.\n", rem_id);
            pauseScreen();
            continue;
        }

        char ask_rem[140];
        snprintf(ask_rem, sizeof(ask_rem), "Remove [%s] %s (Qty: %02d | Unit: $%.0f)?",
                 order_lines[found].id, order_lines[found].name,
                 order_lines[found].qty, order_lines[found].unit_price);

        if (promptYesNoRedraw(headerOrderTable, &octx, "Compra - Paso 2: Confirmar quitar item", ask_rem) == 'Y') {
            for (int i = found; i < order_count - 1; i++) {
                order_lines[i] = order_lines[i + 1];
            }
            order_count--;
        }

        if (order_count > 0) {
            OrderCtx octx2 = {order_lines, order_count};
            if (promptYesNoRedraw(headerOrderTable, &octx2, "Compra - Paso 2: Quitar otro item",
                                  "Desea quitar otro producto del pedido?") == 'N') {
                break;
            }
        }
    }

    if (order_count == 0) {
        clearScreen();
        printf("Todos los items fueron quitados. Compra cancelada.\n");
        pauseScreen();
        return;
    }

    /* 3. Resumen con IVA 21% y confirmacion */
    double subtotal = 0.0;
    for (int i = 0; i < order_count; i++) {
        subtotal += order_lines[i].line_total;
    }
    double iva = subtotal * IVA_RATE;
    double total_payable = subtotal + iva;

    clearScreen();
    printf("-------------------\n");
    printf("Order Summary\n");
    printf("-------------------\n");
    printf("Subtotal (%d items)      : $%.2f\n", order_count, subtotal);
    printf("IVA / Tax (21%%)         : $%.2f\n", iva);
    printf("---------------------------------------------\n");
    printf("TOTAL PAYABLE           : $%.2f\n", total_payable);
    printf("=============================================\n\n");
    printf("Confirm final order? [Y/N]: ");
    fflush(stdout);

    char cbuf[32];
    char final_ans = 'N';
    while (1) {
        if (!fgets(cbuf, sizeof(cbuf), stdin)) break;
        trimNewline(cbuf);
        if (strlen(cbuf) == 1) {
            char c = (char)toupper((unsigned char)cbuf[0]);
            if (c == 'Y' || c == 'N') {
                final_ans = c;
                break;
            }
        }
        printf("Escriba Y o N: ");
        fflush(stdout);
    }

    if (final_ans != 'Y') {
        clearScreen();
        printf("Compra cancelada.\n");
        pauseScreen();
        return;
    }

    /* 4. Datos del comprador y comprobante */
    PurchaseRecord rec;
    memset(&rec, 0, sizeof(rec));

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 1/9: Nro de factura",
                     "INVOICE ID", "Case-sensitive, ej: #ORD-2026-0842",
                     rec.invoice_id, sizeof(rec.invoice_id), 0);

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 2/9: Fecha y hora",
                     "DATE / TIME", "Admite espacios, ej: 09/12/2026 - 04:45:00",
                     rec.datetime, sizeof(rec.datetime), 1);

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 3/9: Nombre completo",
                     "CUSTOMER", "Case-sensitive, admite espacios, ej: Lucas M. Fernandez",
                     rec.customer, sizeof(rec.customer), 1);

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 4/9: DNI",
                     "TAX ID (DNI)", "Sin espacios, ej: 38.492.110",
                     rec.dni, sizeof(rec.dni), 0);

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 5/9: Correo electronico",
                     "EMAIL", "Sin espacios, ej: cliente@mail.com",
                     rec.email, sizeof(rec.email), 0);

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 6/9: Medio de pago",
                     "PAYMENT METHOD", "Admite espacios, ej: Bank Transfer o Credit Card",
                     rec.payment_method, sizeof(rec.payment_method), 1);

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 7/9: Comprobante / Transferencia",
                     "TRANSFER / REF", "Sin espacios, ej: 994102 o N/A si no aplica",
                     rec.transfer_ref, sizeof(rec.transfer_ref), 0);

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 8/9: Estado de la compra",
                     "STATUS", "Case-sensitive, ej: COMPLETED",
                     rec.status, sizeof(rec.status), 1);

    promptTextRedraw(headerBuyerData, NULL, "Comprador - Paso 9/9: Caja / Terminal",
                     "CASHIER ID", "Sin espacios, ej: TERM-01",
                     rec.cashier_id, sizeof(rec.cashier_id), 0);

    rec.item_count = order_count;
    for (int i = 0; i < order_count; i++) {
        rec.items[i] = order_lines[i];
        int p_idx = findProductIndexById(products, *count, order_lines[i].id);
        if (p_idx != -1) {
            products[p_idx].qty -= order_lines[i].qty;
            if (products[p_idx].qty < 0) products[p_idx].qty = 0;
        }
    }
    rec.subtotal = subtotal;
    rec.iva = iva;
    rec.total_paid = total_payable;

    appendPurchaseToBinary(&rec);
    saveProductsToTxt(products, *count);

    clearScreen();
    printf("[OK] Compra registrada en %s y stock actualizado en %s.\n", HISTORY_FILE, PRODUCTS_FILE);
    pauseScreen();
}

void sectionViewOrSearchHistory(void) {
    int opt = promptIntRedraw(NULL, NULL, "Historial de compras (BIN)",
                              "1=Ver todo en orden | 2=Buscar DNI | 3=Buscar Transferencia | 4=Buscar Email | 0=Volver",
                              "0 a 4", 0, 4);
    if (opt == 0) return;

    char query[100] = "";
    char query_lower[100] = "";

    if (opt == 2) {
        promptTextRedraw(NULL, NULL, "Buscar por DNI",
                         "DNI", "Tal como figura en el registro, ej: 38.492.110",
                         query, sizeof(query), 0);
        toLowerCopy(query, query_lower, sizeof(query_lower));
    } else if (opt == 3) {
        promptTextRedraw(NULL, NULL, "Buscar por Transferencia / Ref",
                         "Nro de transferencia", "Sin espacios, ej: 994102",
                         query, sizeof(query), 0);
        toLowerCopy(query, query_lower, sizeof(query_lower));
    } else if (opt == 4) {
        promptTextRedraw(NULL, NULL, "Buscar por Email",
                         "EMAIL", "Sin espacios, ej: lfernandez@mail.com",
                         query, sizeof(query), 0);
        toLowerCopy(query, query_lower, sizeof(query_lower));
    }

    clearScreen();
    printf("-------------------\n");
    printf("Purchase History Log\n");
    printf("-------------------\n\n");

    FILE *fp = fopen(HISTORY_FILE, "rb");
    if (!fp) {
        printf("No hay registros en %s.\n", HISTORY_FILE);
        pauseScreen();
        return;
    }

    PurchaseRecord rec;
    int total_records = 0;
    int matched_records = 0;
    double matched_revenue = 0.0;

    while (fread(&rec, sizeof(PurchaseRecord), 1, fp) == 1) {
        total_records++;
        int match = 0;

        char dni_l[24], ref_l[48], mail_l[64];
        toLowerCopy(rec.dni, dni_l, sizeof(dni_l));
        toLowerCopy(rec.transfer_ref, ref_l, sizeof(ref_l));
        toLowerCopy(rec.email, mail_l, sizeof(mail_l));

        switch (opt) {
            case 1: match = 1; break;
            case 2: match = (strcmp(dni_l, query_lower) == 0); break;
            case 3: match = (strcmp(ref_l, query_lower) == 0); break;
            case 4: match = (strcmp(mail_l, query_lower) == 0); break;
            default: match = 0; break;
        }

        if (match) {
            printPurchaseRecord(&rec);
            matched_records++;
            matched_revenue += rec.total_paid;
        }
    }

    fclose(fp);

    if (matched_records == 0) {
        printf("No se encontraron compras con ese criterio.\n");
    } else {
        printf("-------------------------------------------------------------------------------------------------------------\n");
        printf("Showing %d of %d records | Total Revenue: $%.2f\n",
               matched_records, total_records, matched_revenue);
    }

    pauseScreen();
}

/* ----------------- Menu principal ----------------- */

void headerMainMenu(const void *raw) {
    (void)raw;
    printf("-------------------\n");
    printf("Store & Order System\n");
    printf("-------------------\n");
    printf("1. Ver productos (TXT)\n");
    printf("2. Anadir producto (TXT)\n");
    printf("3. Editar o eliminar producto por ID (TXT)\n");
    printf("4. Realizar compra / Add Order Details (IVA 21%% -> BIN)\n");
    printf("5. Ver historial o buscar en BIN (DNI / Transferencia / Email)\n");
    printf("0. Salir\n\n");
}

int main(void) {
    applyConsoleCyan();
    Product products[MAX_PRODUCTS];
    int product_count = 0;

    loadProductsFromTxt(products, &product_count);
    seedDefaultHistoryIfEmpty();

    int running = 1;
    while (running) {
        int option = promptIntRedraw(headerMainMenu, NULL, "Menu Principal",
                                     "Opcion", "0 a 5", 0, 5);

        switch (option) {
            case 1:
                sectionViewProducts(products, product_count);
                break;
            case 2:
                sectionAddProduct(products, &product_count);
                break;
            case 3:
                sectionEditOrDeleteProduct(products, &product_count);
                break;
            case 4:
                sectionCreatePurchaseOrder(products, &product_count);
                break;
            case 5:
                sectionViewOrSearchHistory();
                break;
            case 0:
                clearScreen();
                printf("Saliendo...\n");
                running = 0;
                break;
            default:
                break;
        }
    }

    return 0;
}
