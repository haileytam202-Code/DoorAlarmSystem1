/**
 * @author Yunke Chen
 */

import com.fazecast.jSerialComm.*;
import javax.swing.*;
import java.awt.*;
import java.awt.event.*;
import java.io.*;


public class DoorAlarmGUI {
    private SerialPort port;
    private BufferedReader reader;
    private PrintWriter writer;


    private JLabel statusLabel, distanceLabel, alarmLabel;
    private JTextField newPinField;
    private JButton setPinButton, lockButton, unlockButton;
    private JTextArea logArea;
    private JFrame frame;


    private volatile boolean running = true;
    private volatile boolean connected = false;
    private long lastHeartbeat = System.currentTimeMillis();
    private Thread readerThread;


    // State tracking for conditional logging
    private String lastDoorState = "";
    private boolean lastAlarmState = false;


    public DoorAlarmGUI() {
        String selectedPort = selectSerialPort();
        if (selectedPort == null) {
            JOptionPane.showMessageDialog(null, "No port selected. Exiting.");
            System.exit(0);
        }
        setupSerial(selectedPort);
        createGUI();
        startReading();
        startHeartbeatMonitor();
    }


    private String selectSerialPort() {
        SerialPort[] ports = SerialPort.getCommPorts();
        if (ports.length == 0) {
            JOptionPane.showMessageDialog(null, "No serial ports found. Check connection.");
            return null;
        }
        JComboBox<String> portList = new JComboBox<>();
        for (SerialPort p : ports) {
            portList.addItem(p.getSystemPortName());
        }
        JPanel panel = new JPanel(new BorderLayout());
        panel.add(new JLabel("Select the port where your Pico is connected:"), BorderLayout.NORTH);
        panel.add(portList, BorderLayout.CENTER);
        int result = JOptionPane.showConfirmDialog(null, panel, "Select Pico Port",
                JOptionPane.OK_CANCEL_OPTION, JOptionPane.QUESTION_MESSAGE);
        if (result == JOptionPane.OK_OPTION) {
            return (String) portList.getSelectedItem();
        }
        return null;
    }


    private void setupSerial(String portName) {
        SerialPort picoPort = SerialPort.getCommPort(portName);
        if (picoPort == null) {
            JOptionPane.showMessageDialog(null, "Port " + portName + " not found.");
            System.exit(1);
        }
        picoPort.openPort();
        picoPort.setBaudRate(115200);
        picoPort.setComPortTimeouts(SerialPort.TIMEOUT_READ_SEMI_BLOCKING, 1000, 0);
        try {
            reader = new BufferedReader(new InputStreamReader(picoPort.getInputStream()));
            writer = new PrintWriter(picoPort.getOutputStream(), true);
            port = picoPort;
            connected = true;
            log("Connected to " + portName);
        } catch (Exception e) {
            JOptionPane.showMessageDialog(null, "Failed to connect: " + e.getMessage());
            System.exit(1);
        }
    }


    private void createGUI() {
        frame = new JFrame("Door Alarm Control");
        frame.setDefaultCloseOperation(JFrame.DO_NOTHING_ON_CLOSE);
        frame.addWindowListener(new WindowAdapter() {
            public void windowClosing(WindowEvent e) { shutdown(); }
        });
        frame.setSize(550, 450);
        frame.setLayout(new BorderLayout());


        JPanel topPanel = new JPanel(new GridLayout(3, 2));
        topPanel.add(new JLabel("Door Status:"));
        statusLabel = new JLabel("Unknown");
        topPanel.add(statusLabel);
        topPanel.add(new JLabel("Distance (cm):"));
        distanceLabel = new JLabel("--");
        topPanel.add(distanceLabel);
        topPanel.add(new JLabel("Alarm:"));
        alarmLabel = new JLabel("--");
        topPanel.add(alarmLabel);


        JPanel midPanel = new JPanel(new FlowLayout());
        midPanel.add(new JLabel("New PIN (4 digits):"));
        newPinField = new JTextField(5);
        midPanel.add(newPinField);
        setPinButton = new JButton("Set PIN");
        setPinButton.addActionListener(e -> {
            String pin = newPinField.getText().trim();
            if (pin.length() != 4) {
                JOptionPane.showMessageDialog(frame, "PIN must be exactly 4 digits", "Error", JOptionPane.ERROR_MESSAGE);
            } else if (!pin.matches("\\d+")) {
                JOptionPane.showMessageDialog(frame, "PIN must contain only digits", "Error", JOptionPane.ERROR_MESSAGE);
            } else {
                sendCommand("SETPIN:" + pin);
            }
        });
        midPanel.add(setPinButton);
        lockButton = new JButton("LOCK");
        lockButton.addActionListener(e -> sendCommand("LOCK"));
        unlockButton = new JButton("UNLOCK");
        unlockButton.addActionListener(e -> sendCommand("UNLOCK"));
        midPanel.add(lockButton);
        midPanel.add(unlockButton);


        logArea = new JTextArea(12, 45);
        logArea.setEditable(false);
        JScrollPane scrollPane = new JScrollPane(logArea);
        frame.add(topPanel, BorderLayout.NORTH);
        frame.add(midPanel, BorderLayout.CENTER);
        frame.add(scrollPane, BorderLayout.SOUTH);
        frame.setVisible(true);
    }


    private void startReading() {
        readerThread = new Thread(() -> {
            while (running) {
                try {
                    String line = reader.readLine();
                    if (line == null) continue;
                    lastHeartbeat = System.currentTimeMillis();


                    if (line.startsWith("STATUS:")) {
                        try {
                            String[] parts = line.substring(7).split(",");
                            if (parts.length < 3) throw new Exception("Malformed STATUS");
                            String doorState = parts[0];
                            float dist = Float.parseFloat(parts[1].substring(5));
                            boolean alarmOn = parts[2].substring(6).equals("ON");


                            SwingUtilities.invokeLater(() -> {
                                statusLabel.setText(doorState);
                                distanceLabel.setText(String.format("%.1f", dist));
                                alarmLabel.setText(alarmOn ? "ACTIVE" : "OFF");
                            });


                            // Log only on door state change
                            if (!doorState.equals(lastDoorState)) {
                                log("[STATUS] Door changed: " + lastDoorState + " -> " + doorState);
                                lastDoorState = doorState;
                            }
                            // Log only on alarm state change
                            if (alarmOn != lastAlarmState) {
                                log("[STATUS] Alarm changed: " + (lastAlarmState ? "ON" : "OFF") + " -> " + (alarmOn ? "ON" : "OFF"));
                                lastAlarmState = alarmOn;
                            }
                        } catch (Exception e) {
                            log("ERROR: Failed to parse status line: " + line);
                        }
                    }
                    else if (line.startsWith("PIN_CHANGED_OK")) {
                        log("[OK] PIN changed successfully");
                        JOptionPane.showMessageDialog(frame, "PIN changed successfully!");
                    }
                    else if (line.startsWith("PIN_CHANGED_FAIL")) {
                        log("[ERROR] PIN change failed (must be 4 digits)");
                        JOptionPane.showMessageDialog(frame, "Error: PIN must be exactly 4 digits", "Error", JOptionPane.ERROR_MESSAGE);
                    }
                    else if (line.equals("DOOR_LOCKED")) {
                        log("[EVENT] Door locked");
                    }
                    else if (line.equals("DOOR_UNLOCKED")) {
                        log("[EVENT] Door unlocked");
                    }
                    else if (line.equals("ALARM_TRIGGERED")) {
                        log("[ALARM] People detected! Alarm active.");
                    }
                    else if (line.equals("ALARM_STOPPED")) {
                        log("[ALARM] Alarm stopped.");
                    }
                    else if (line.startsWith("ERROR:")) {
                        log("[ERROR from Pico] " + line);
                    }
                    else if (line.equals("READY")) {
                        log("Pico is ready");
                        connected = true;
                    }
                    else if (line.trim().length() > 0) {
                        log("[UNKNOWN] " + line);
                    }
                } catch (IOException e) {
                    if (running) {
                        log("ERROR: Serial read failed: " + e.getMessage());
                        connected = false;
                        try { Thread.sleep(3000); } catch (InterruptedException ie) {}
                        if (running) reconnect();
                        break;
                    }
                }
            }
        });
        readerThread.start();
    }


    private void startHeartbeatMonitor() {
        new Thread(() -> {
            while (running) {
                try { Thread.sleep(5000); } catch (InterruptedException e) {}
                if (connected && (System.currentTimeMillis() - lastHeartbeat > 8000)) {
                    log("WARNING: No heartbeat from Pico for 8 seconds");
                    connected = false;
                    SwingUtilities.invokeLater(() -> statusLabel.setText("NO HEARTBEAT"));
                }
            }
        }).start();
    }


    private void reconnect() {
        log("Attempting to reconnect...");
        if (port != null && port.isOpen()) port.closePort();
        String selectedPort = selectSerialPort();
        if (selectedPort == null) {
            log("Reconnection cancelled.");
            running = false;
            return;
        }
        setupSerial(selectedPort);
        startReading();
    }


    private void sendCommand(String cmd) {
        if (!connected || writer == null) {
            log("ERROR: Not connected to Pico");
            JOptionPane.showMessageDialog(frame, "Not connected to Pico", "Error", JOptionPane.ERROR_MESSAGE);
            return;
        }
        writer.println(cmd);
        if (writer.checkError()) {
            log("ERROR: Failed to send command - write error");
            JOptionPane.showMessageDialog(frame, "Failed to send command", "Error", JOptionPane.ERROR_MESSAGE);
            connected = false;
        } else {
            log("[SENT] " + cmd);
        }
    }


    private void log(String msg) {
        SwingUtilities.invokeLater(() -> {
            logArea.append(msg + "\n");
            logArea.setCaretPosition(logArea.getDocument().getLength());
        });
    }


    private void shutdown() {
        running = false;
        connected = false;
        if (readerThread != null) readerThread.interrupt();
        if (port != null && port.isOpen()) port.closePort();
        log("Application closed");
        frame.dispose();
        System.exit(0);
    }


    public static void main(String[] args) {
        SwingUtilities.invokeLater(DoorAlarmGUI::new);
    }
}


