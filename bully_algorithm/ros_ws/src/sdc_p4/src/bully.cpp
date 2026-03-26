#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/float64.hpp>
#include <std_msgs/msg/int32.hpp>
#include <chrono>
#include <unistd.h>
#include <set>

using namespace std::chrono_literals;
using std::placeholders::_1;

class BullyNode : public rclcpp::Node 
{
public:
    BullyNode() : Node("bully_node_" + std::to_string(getpid()))
    {
        rclcpp::QoS qos_settings(rclcpp::QoSInitialization::from_rmw(rmw_qos_profile_default));
        qos_settings.keep_last(10);
        qos_settings.reliable();
        qos_settings.durability_volatile();
        
        // Publishers
        heartbeat_pub = this->create_publisher<std_msgs::msg::Float64>("/sdc/p4/heartbeat", qos_settings);
        election_pub = this->create_publisher<std_msgs::msg::Int32>("/sdc/p4/election", qos_settings);
        new_leader_pub = this->create_publisher<std_msgs::msg::Int32>("/sdc/p4/new_leader", qos_settings);
        candidates_election_pub = this->create_publisher<std_msgs::msg::Int32>("/sdc/p4/candidates_election", qos_settings);

        // Subscribers
        heartbeat_sub = this->create_subscription<std_msgs::msg::Float64>(
            "/sdc/p4/heartbeat", qos_settings, std::bind(&BullyNode::heartbeatCallback, this, _1));

        election_sub = this->create_subscription<std_msgs::msg::Int32>(
            "/sdc/p4/election", qos_settings, std::bind(&BullyNode::electionCallback, this, _1));

        new_leader_sub = this->create_subscription<std_msgs::msg::Int32>(
            "/sdc/p4/new_leader", qos_settings, std::bind(&BullyNode::newLeaderCallback, this, _1));

        candidates_election_sub = this->create_subscription<std_msgs::msg::Int32>(
            "/sdc/p4/candidates_election", qos_settings, std::bind(&BullyNode::candidatesCallback, this, _1));
            
        
        node_pid = getpid();

        std::string init_role = this->declare_parameter<std::string>("role", "follower");

        if (init_role == "leader") {
            actual_role = "leader";
        } else {
            actual_role = "follower";
        }

        heartbeat_timer = this->create_wall_timer(
            5s, std::bind(&BullyNode::heartbeat_timer_callback, this));

        heartbeat_check_timer_ = this->create_wall_timer(
            6s, std::bind(&BullyNode::check_heartbeat_timer_callback, this));

        last_heartbeat = this->now();
        election_init = this->now();


        if (actual_role == "leader") {
            heartbeat_timer->reset();
        } else {
            heartbeat_timer->cancel();
        }
    }

private:
    int node_pid;
    std::string actual_role;
    std::set<int> candidates;
    bool election_in_progress = false;

    rclcpp::Publisher<std_msgs::msg::Float64>::SharedPtr heartbeat_pub;
    rclcpp::Publisher<std_msgs::msg::Int32>::SharedPtr election_pub;
    rclcpp::Publisher<std_msgs::msg::Int32>::SharedPtr new_leader_pub;
    rclcpp::Publisher<std_msgs::msg::Int32>::SharedPtr candidates_election_pub;

    rclcpp::Subscription<std_msgs::msg::Float64>::SharedPtr heartbeat_sub;
    rclcpp::Subscription<std_msgs::msg::Int32>::SharedPtr election_sub;
    rclcpp::Subscription<std_msgs::msg::Int32>::SharedPtr new_leader_sub;
    rclcpp::Subscription<std_msgs::msg::Int32>::SharedPtr candidates_election_sub;

    rclcpp::TimerBase::SharedPtr heartbeat_timer;
    rclcpp::TimerBase::SharedPtr heartbeat_check_timer_;
    rclcpp::TimerBase::SharedPtr election_timer;
    rclcpp::Time last_heartbeat;
    rclcpp::Time election_init;

    void startElection() 
    {
        RCLCPP_INFO(this->get_logger(), "[%s] Send message to start election", actual_role.c_str());
        
        auto election_msg = std_msgs::msg::Int32();
        election_msg.data = 0;
        election_pub->publish(election_msg);
    }

    void heartbeat_timer_callback()
    {
        if (actual_role == "leader") {
            auto msg = std_msgs::msg::Float64();
            msg.data = this->now().seconds();
            heartbeat_pub->publish(msg);

            RCLCPP_INFO(this->get_logger(), "[%s] Sending heartbeat", actual_role.c_str());
        }
    }

    void check_heartbeat_timer_callback()
    {
        if (actual_role == "follower") {
            auto current_time = this->now();
            auto elapsed_time = (current_time - last_heartbeat).seconds();

            if (elapsed_time > 10.0) {
                RCLCPP_INFO(this->get_logger(), "[%s] No heartbeat received in the last %.0f seconds!", 
                           actual_role.c_str(), elapsed_time);
                startElection();
            }                                       
        }
    }

    void heartbeatCallback(const std_msgs::msg::Float64::SharedPtr /*msg*/)
    {
        if (actual_role == "follower") {
            last_heartbeat = this->now();
            RCLCPP_INFO(this->get_logger(), "[%s] Received heartbeat", actual_role.c_str());
        }
    }

    void electionCallback(const std_msgs::msg::Int32::SharedPtr /*msg*/)
    {
        if (!election_in_progress)
        {
            election_in_progress = true;
            actual_role = "election";
            candidates.clear();
            election_init = this->now();

            election_timer = this->create_wall_timer(
                4s, std::bind(&BullyNode::finish_election_callback, this));
        }

        RCLCPP_INFO(this->get_logger(), "[%s] Received message for starting the election", actual_role.c_str());

        auto candidate_msg = std_msgs::msg::Int32();
        candidate_msg.data = node_pid;
        candidates_election_pub->publish(candidate_msg);

        RCLCPP_INFO(this->get_logger(), "[%s] Sending my PID for leader election: %d", 
                   actual_role.c_str(), node_pid);
    }

    void finish_election_callback()
    {
        if (election_in_progress && actual_role == "election" && !candidates.empty()) {
            int highest_pid = *std::max_element(candidates.begin(), candidates.end());

            if (highest_pid == node_pid) {
                auto leader_msg = std_msgs::msg::Int32();
                leader_msg.data = node_pid;
                new_leader_pub->publish(leader_msg);

                RCLCPP_INFO(this->get_logger(), "[%s] Sending my PID to set the new leader : %d", 
                           actual_role.c_str(), node_pid);
            }
        }

        if (election_timer) {
            election_timer->cancel();
            election_timer = nullptr;
        }
    }

    void newLeaderCallback(const std_msgs::msg::Int32::SharedPtr msg)
    {
        int leader_pid = msg->data;

        if (actual_role == "election") {
            RCLCPP_INFO(this->get_logger(), "[%s] Received leader PID. %d", 
                       actual_role.c_str(), leader_pid);
            
            if (leader_pid == node_pid) {
                actual_role = "leader";
                RCLCPP_INFO(this->get_logger(), "[%s] I'm the new leader", actual_role.c_str());
                heartbeat_timer->reset();
                last_heartbeat = this->now();
            } else {
                actual_role = "follower";
                RCLCPP_INFO(this->get_logger(), "[%s] There is a new lider %d", 
                           actual_role.c_str(), leader_pid);

                heartbeat_timer->cancel();
                last_heartbeat = this->now();
            }

            election_in_progress = false;
            candidates.clear();
        }
    }

    void candidatesCallback(const std_msgs::msg::Int32::SharedPtr msg)
    {
        if (actual_role == "election") {
            int candidate_pid = msg->data;
            candidates.insert(candidate_pid);

            RCLCPP_INFO(this->get_logger(), "[%s] Received candidate leader %d", 
                       actual_role.c_str(), candidate_pid);
        }
    }
};

int main(int argc, char **argv)
{
    rclcpp::init(argc, argv);

    auto bully_node = std::make_shared<BullyNode>();
    rclcpp::spin(bully_node);

    rclcpp::shutdown();
    
    return 0;
}