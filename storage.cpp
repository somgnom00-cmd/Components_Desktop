// Последовательная обработка формата: 32 байта HMAC и записи по 248 байт.
#include "storage.hpp"
#include "errors.hpp"

using namespace std;

// Записывает одно из четырёх целочисленных полей младшим байтом вперёд.
static void writeNumber(ostream& out, int32_t number) {
    // Явный порядок байтов сохраняет один формат независимо от выравнивания структуры.
    uint32_t value = static_cast<uint32_t>(number);
    for (int i = 0; i < 4; ++i) {
        out.put(static_cast<char>(value & 255));
        value >>= 8;
    }
}

// Собирает четыре байта в целое число. Короткое поле и значения вне диапазона отклоняются.
static int32_t readNumber(istream& in) {
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) {
        int byte = in.get();
        if (byte == EOF) throw FileError("Неверный формат записи.");
        value |= static_cast<uint32_t>(byte) << (8 * i);
    }
    if (value > INT32_MAX) throw FileError("Неверный формат числового поля.");
    return static_cast<int32_t>(value);
}

// Пишет поля по отдельности, поэтому компилятор не добавляет в файл байты выравнивания.
void RecordWriter::append(const Component& item) {
    auto& out = file.stream;
    validate(item);
    if (count >= maxRecords) throw InputError("Достигнут предел: 100 000 позиций.");
    out.write(item.inv_number, sizeof(item.inv_number));
    out.write(item.category, sizeof(item.category));
    out.write(item.model, sizeof(item.model));
    out.write(item.manufacturer, sizeof(item.manufacturer));
    for (auto number : {item.quantity, item.min_stock, item.price, item.status})
        writeNumber(out, number);
    if (!out) throw FileError("Ошибка записи комплектующего.");
    ++count;
}

// На границе записей EOF означает завершение обхода. Внутри записи EOF означает ошибку.
bool readNext(istream& in, Component& item) {
    if (in.peek() == EOF) {
        if (in.bad() || !in.eof()) throw FileError("Ошибка чтения записей.");
        return false;
    }
    in.read(item.inv_number, sizeof(item.inv_number));
    in.read(item.category, sizeof(item.category));
    in.read(item.model, sizeof(item.model));
    in.read(item.manufacturer, sizeof(item.manufacturer));
    item.quantity = readNumber(in);
    item.min_stock = readNumber(in);
    item.price = readNumber(in);
    item.status = readNumber(in);
    try { validate(item); }
    catch (const InputError& error) { throw FileError(string("Неверный формат записи. ") + error.what()); }
    return true;
}

// Сохраняет каталог и ключ на время сеанса.
Storage::Storage(const filesystem::path& directory, const Key& key) : directory(directory), key(key) {}

// По виду файла выбирает имя, которое также участвует в вычислении HMAC.
filesystem::path Storage::path(FileKind kind) const {
    return directory / (kind == FileKind::Main ? "components.bin" : "low_stock.bin");
}

// Сначала проверяет весь файл. Вызывающий код получает доступ к записям только после сравнения HMAC.
ifstream Storage::open(FileKind kind) const {
    auto name = path(kind);
    auto in = openInput(name);
    // Сначала исключаем слишком большие файлы, не читая их целиком.
    constexpr streamoff header = 32;
    constexpr streamoff record = 248;
    in.seekg(0, ios::end);
    streamoff length = in.tellg();
    if (length < 0) throw FileError("Не удалось определить размер файла.");
    if (length > header + record * static_cast<streamoff>(maxRecords))
        throw FileError("Файл слишком большой: допускается до 100 000 позиций.");
    in.seekg(0);
    Key stored{};
    if (!in.read(reinterpret_cast<char*>(stored.data()), stored.size()))
        throw FileError("Неверный формат файла: отсутствует полный заголовок.");
    if (!sameKey(stored, fileTag(in, key, name.filename().string())))
        throw FileError("Нарушена целостность файла");

    // После проверки поток дошёл до EOF. Убираем этот признак перед перемещением по файлу.
    in.clear();
    if (length < header || (length - header) % record != 0)
        throw FileError("Неверный формат файла: неполная запись.");
    in.seekg(header);
    if (!in) throw FileError("Ошибка чтения записей.");
    return in;
}

// Существующий файл проверяем также по содержимому полей, прежде чем разрешить замену.
RecordWriter Storage::writer(FileKind kind) const {
    if (dataFileExists(path(kind))) {
        auto in = open(kind);
        Component item{};
        while (readNext(in, item)) { /* Проверка полей выполняется в readNext. */ }
    }
    return RecordWriter(path(kind), key);
}

// Первые 32 байта временно нулевые: настоящий тег можно вычислить только после последней записи.
RecordWriter::RecordWriter(const filesystem::path& path, const Key& key)
    : file(path), key(key), purpose(path.filename().string()) {
    Key blank{};
    file.stream.write(reinterpret_cast<const char*>(blank.data()), blank.size());
}

// Читает уже записанные байты из временного файла, вписывает тег в заголовок и подтверждает замену.
void RecordWriter::finish() {
    auto& out = file.stream;
    out.flush();
    if (!out) throw FileError("Ошибка записи " + purpose);
    out.seekg(32);
    auto tag = fileTag(out, key, purpose);
    out.clear();
    out.seekp(0);
    out.write(reinterpret_cast<const char*>(tag.data()), tag.size());
    file.commit();
}
