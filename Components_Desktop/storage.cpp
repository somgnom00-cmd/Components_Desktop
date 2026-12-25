#include "storage.hpp"
#include "errors.hpp"

using namespace std;

static void writeNumber(ostream& out, int32_t number) {
    uint32_t value = static_cast<uint32_t>(number);
    for (int i = 0; i < 4; ++i) {
        out.put(static_cast<char>(value & 255));
        value >>= 8;
    }
}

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

Storage::Storage(const filesystem::path& directory, const Key& key) : directory(directory), key(key) {}

filesystem::path Storage::path(FileKind kind) const {
    return directory / (kind == FileKind::Main ? "components.bin" : "low_stock.bin");
}

ifstream Storage::open(FileKind kind) const {
    auto name = path(kind);
    auto in = openInput(name);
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

    in.clear();
    if (length < header || (length - header) % record != 0)
        throw FileError("Неверный формат файла: неполная запись.");
    in.seekg(header);
    if (!in) throw FileError("Ошибка чтения записей.");
    return in;
}

RecordWriter Storage::writer(FileKind kind) const {
    if (dataFileExists(path(kind))) {
        auto in = open(kind);
        Component item{};
        while (readNext(in, item)) {  }
    }
    return RecordWriter(path(kind), key);
}

RecordWriter::RecordWriter(const filesystem::path& path, const Key& key)
    : file(path), key(key), purpose(path.filename().string()) {
    Key blank{};
    file.stream.write(reinterpret_cast<const char*>(blank.data()), blank.size());
}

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
