# Пример 08б: IPC-клиент автора (`sample.ipc-client`)

Зависимый мод пары `sample.ipc-hub` + `sample.ipc-client` (`"requires": ["sample.ipc-hub"]`). Подписывается на `status`/`ping`, читает `shared_state.json` из общей папки автора и отправляет команды хабу.
